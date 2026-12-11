/* The player's PAL disc, for the language builders: see pal_disc.h. */
#include "pal_disc.h"

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <libchdr/chd.h>
#include "miniz.h"
#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#define MKDIR(p) mkdir(p, 0777)
#endif

int pal_disc_sector(Disc *d, uint32_t lba, uint8_t out[2352]) {
    if (d->f) return !fseek(d->f, (long)lba * 2352, SEEK_SET) && fread(out, 1, 2352, d->f) == 2352;
    uint32_t h = lba / d->per_hunk;
    if (h != d->cached) {
        if (chd_read(d->chd, h, d->hunk) != CHDERR_NONE) return 0;
        d->cached = h;
    }
    memcpy(out, d->hunk + (size_t)(lba % d->per_hunk) * 2448, 2352);   /* (a CD frame: the sector, then its subcode) */
    return 1;
}

static int sectors(Disc *d, uint32_t lba, uint32_t n, uint8_t *out) {   /* their 2048 data bytes */
    uint8_t raw[2352];
    for (uint32_t i = 0; i < n; i++) {
        if (!pal_disc_sector(d, lba + i, raw)) return 0;
        memcpy(out + i * 2048, raw + (raw[15] == 2 ? 24 : 16), 2048);
    }
    return 1;
}

/* An ISO 9660 directory's files, into d->files (folders as "B/"). */
static void walk(Disc *d, uint32_t lba, uint32_t size, const char *path, int depth) {
    uint32_t ns = (size + 2047) / 2048;
    if (depth > 4 || ns > 64) return;
    uint8_t *buf = malloc(ns * 2048);
    if (!buf || !sectors(d, lba, ns, buf)) { free(buf); return; }
    for (uint32_t i = 0; i < ns * 2048;) {
        uint8_t l = buf[i];
        if (!l) { i = (i / 2048 + 1) * 2048; continue; }
        if (i + l > ns * 2048 || l < 34) break;
        const uint8_t *r = buf + i;
        i += l;
        int nl = r[32];
        if (nl == 1 && r[33] <= 1) continue;     /* (. and ..) */
        char name[64], full[64];
        int k = 0;
        for (int j = 0; j < nl && r[33 + j] != ';' && k < 30; j++) name[k++] = (char)r[33 + j];
        name[k] = 0;
        snprintf(full, sizeof full, "%s%s", path, name);
        if (r[25] & 2) {
            char sub[72];
            snprintf(sub, sizeof sub, "%s/", full);
            walk(d, rd32(r + 2), rd32(r + 10), sub, depth + 1);
            continue;
        }
        if (d->n == d->cap) {
            d->cap = d->cap ? d->cap * 2 : 128;
            DFile *nf = realloc(d->files, (size_t)d->cap * sizeof *nf);
            if (!nf) break;
            d->files = nf;
        }
        DFile *f = &d->files[d->n++];
        snprintf(f->name, sizeof f->name, "%s", full);
        f->lba = rd32(r + 2);
        f->size = rd32(r + 10);
    }
    free(buf);
}

static int ends_with(const char *s, const char *lower, const char *upper) {
    size_t l = strlen(s), n = strlen(lower);
    return l > n && (!strcmp(s + l - n, lower) || !strcmp(s + l - n, upper));
}

/* A .cue: the .bin it names (same folder); anything else: itself. */
static void cue_bin(const char *cue, char *out, size_t n) {
    snprintf(out, n, "%s", cue);
    if (!ends_with(cue, ".cue", ".CUE")) return;
    FILE *f = fopen(cue, "r");
    char line[512];
    while (f && fgets(line, sizeof line, f)) {
        char *a = strchr(line, '"'), *b = a ? strchr(a + 1, '"') : NULL;
        if (strstr(line, "FILE") && a && b) {
            *b = 0;
            const char *s1 = strrchr(cue, '/'), *s2 = strrchr(cue, '\\');
            const char *sl = s1 > s2 ? s1 : s2;
            int dl = sl ? (int)(sl - cue + 1) : 0;
            snprintf(out, n, "%.*s%s", dl, cue, a + 1);
            break;
        }
    }
    if (f) fclose(f);
}

int pal_disc_open(Disc *d, const char *path, const char *boot, const char *disc_name, char *why, size_t wn) {
    memset(d, 0, sizeof *d);
    if (ends_with(path, ".chd", ".CHD")) {
        if (chd_open(path, CHD_OPEN_READ, NULL, &d->chd) != CHDERR_NONE) { snprintf(why, wn, "couldn't open %s", path); return 0; }
        uint32_t hunk_bytes = chd_get_header(d->chd)->hunkbytes;
        d->per_hunk = hunk_bytes / 2448;
        d->hunk = malloc(hunk_bytes);
        d->cached = 0xFFFFFFFFu;
        if (!d->per_hunk || !d->hunk) { snprintf(why, wn, "%s isn't a CD's CHD", path); return 0; }
    } else {
        char bin[1100];
        cue_bin(path, bin, sizeof bin);
        if (!(d->f = fopen(bin, "rb"))) { snprintf(why, wn, "couldn't open %s", bin); return 0; }
    }
    uint8_t pvd[2048];
    if (!sectors(d, 16, 1, pvd) || memcmp(pvd + 1, "CD001", 5)) {
        snprintf(why, wn, "not a raw PlayStation disc image (.bin/.cue or .chd)");
        return 0;
    }
    walk(d, rd32(pvd + 156 + 2), rd32(pvd + 156 + 10), "", 0);
    if (!pal_disc_file(d, boot)) { snprintf(why, wn, "that isn't the %s disc", disc_name); return 0; }
    return 1;
}

void pal_disc_close(Disc *d) {
    if (d->f) fclose(d->f);
    if (d->chd) chd_close(d->chd);
    free(d->hunk);
    free(d->files);
}

const DFile *pal_disc_file(const Disc *d, const char *name) {
    for (int i = 0; i < d->n; i++)
        if (!strcmp(d->files[i].name, name)) return &d->files[i];
    return NULL;
}

uint8_t *pal_disc_read(Disc *d, const char *name, uint32_t *size) {
    const DFile *f = pal_disc_file(d, name);
    if (!f) return NULL;
    uint32_t ns = (f->size + 2047) / 2048;
    uint8_t *b = malloc((size_t)ns * 2048 + 4);
    if (!b || !sectors(d, f->lba, ns, b)) { free(b); return NULL; }
    memset(b + f->size, 0xFF, 4);                /* (an end code past the file, for safety) */
    *size = f->size;
    return b;
}

FILE *pal_create(const char *path) {
    char p[1100];
    snprintf(p, sizeof p, "%s", path);
    for (char *s = p + 1; *s; s++)
        if (*s == '/' || *s == '\\') { char c = *s; *s = 0; MKDIR(p); *s = c; }
    return fopen(path, "wb");
}

int pal_write(const char *path, const void *data, size_t n) {
    FILE *f = pal_create(path);
    if (!f) return 0;
    int ok = fwrite(data, 1, n, f) == n;
    return fclose(f) == 0 && ok;
}

/* An RGBA picture as a PNG file. */
static void png_chunk(uint8_t **o, const char *type, const uint8_t *d, uint32_t n) {
    uint8_t *p = *o;
    p[0] = (uint8_t)(n >> 24); p[1] = (uint8_t)(n >> 16); p[2] = (uint8_t)(n >> 8); p[3] = (uint8_t)n;
    memcpy(p + 4, type, 4);
    memmove(p + 8, d, n);                         /* (the IDAT's data is already there) */
    uint32_t crc = (uint32_t)mz_crc32(0, p + 4, n + 4);
    p[8 + n] = (uint8_t)(crc >> 24); p[9 + n] = (uint8_t)(crc >> 16); p[10 + n] = (uint8_t)(crc >> 8); p[11 + n] = (uint8_t)crc;
    *o = p + 12 + n;
}

int pal_write_png(const char *path, const uint8_t *rgba, uint32_t w, uint32_t h) {
    /* zlib with stored blocks (the port's miniz only inflates): each row
     * filter 0 then its pixels */
    size_t row = (size_t)w * 4 + 1, raw = row * h, blocks = (raw + 65534) / 65535;
    uint8_t *png = malloc(8 + 25 + 12 + 2 + raw + blocks * 5 + 4 + 12);
    if (!png) return 0;
    uint8_t ihdr[13] = {(uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w,
                        (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h, 8, 6, 0, 0, 0};
    uint8_t *o = png + 8;
    memcpy(png, "\x89PNG\r\n\x1a\n", 8);
    png_chunk(&o, "IHDR", ihdr, 13);
    uint8_t *z = o + 8, *q = z;
    *q++ = 0x78;
    *q++ = 0x01;
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < raw;) {
        size_t n = raw - i < 65535 ? raw - i : 65535;
        *q++ = i + n == raw;
        *q++ = (uint8_t)n; *q++ = (uint8_t)(n >> 8); *q++ = (uint8_t)~n; *q++ = (uint8_t)(~n >> 8);
        for (size_t k = 0; k < n; k++, i++) {
            uint8_t v = i % row ? rgba[(i / row) * w * 4 + i % row - 1] : 0;
            *q++ = v;
            a = (a + v) % 65521;
            b = (b + a) % 65521;
        }
    }
    uint32_t ad = b << 16 | a;
    *q++ = (uint8_t)(ad >> 24); *q++ = (uint8_t)(ad >> 16); *q++ = (uint8_t)(ad >> 8); *q++ = (uint8_t)ad;
    png_chunk(&o, "IDAT", z, (uint32_t)(q - z));
    png_chunk(&o, "IEND", (const uint8_t *)"", 0);
    int ok = pal_write(path, png, (size_t)(o - png));
    free(png);
    return ok;
}

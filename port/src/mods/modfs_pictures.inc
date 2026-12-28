/* modfs.c, part: Pictures: TIMs, the PC's BMPs, PICTURES/<file>/<n>.png, HD versions. Included by modfs.c, in this order. */

/* ------------------------------------------------------------ pictures */

static int is_picture(const char *ext) {
    return !strcasecmp(ext, ".PNG") || !strcasecmp(ext, ".BMP") || !strcasecmp(ext, ".JPG") || !strcasecmp(ext, ".JPEG") ||
           !strcasecmp(ext, ".TGA");
}

/* The PC version's BMPs that are the disc's TIMs (modfs_bmp.h): the
 * picture (BMP, PNG, JPG, TGA; a PNG's alpha is transparency) goes into
 * the TIM's place in the TIM's own format and size (scaled to it if it's
 * another, keeping the PS1's look: bigger pictures belong in a texture
 * pack). Paletted TIMs get a palette made for the picture (median cut);
 * a TIM with several palettes (a font's colours) keeps them, the picture
 * drawn with the first one's colours. Black where the original was
 * transparent stays transparent; other black is the darkest blue, which
 * the PS1 doesn't treat as see-through. */
static uint16_t to15(uint32_t rgba) {
    uint16_t v = (uint16_t)(((rgba >> 3) & 31) | ((rgba >> 11) & 31) << 5 | ((rgba >> 19) & 31) << 10);
    return v ? v : 0x0400;
}

static int qch;                                  /* the channel boxes are sorted on */
static int cmp_ch(const void *a, const void *b) {
    int x = (*(const uint16_t *)a >> (5 * qch)) & 31, y = (*(const uint16_t *)b >> (5 * qch)) & 31;
    return x - y;
}

/* Up to n colours for the 15-bit colours c[0..count) (sorted in place). */
static int median_cut(uint16_t *c, size_t count, uint16_t *pal, int n) {
    struct { size_t at, len; } box[256];
    int nb = 1;
    box[0].at = 0;
    box[0].len = count;
    while (nb < n) {
        int pick = -1, pch = 0, best = 0;
        for (int i = 0; i < nb; i++) {           /* the box with the widest spread */
            if (box[i].len < 2) continue;
            for (int ch = 0; ch < 3; ch++) {
                int lo = 31, hi = 0;
                for (size_t k = 0; k < box[i].len; k++) {
                    int v = (c[box[i].at + k] >> (5 * ch)) & 31;
                    if (v < lo) lo = v;
                    if (v > hi) hi = v;
                }
                if (hi - lo > best) { best = hi - lo; pick = i; pch = ch; }
            }
        }
        if (pick < 0) break;
        qch = pch;
        qsort(c + box[pick].at, box[pick].len, sizeof *c, cmp_ch);
        size_t half = box[pick].len / 2;
        box[nb].at = box[pick].at + half;
        box[nb].len = box[pick].len - half;
        box[pick].len = half;
        nb++;
    }
    for (int i = 0; i < nb; i++) {
        uint32_t s[3] = {0, 0, 0};
        for (size_t k = 0; k < box[i].len; k++)
            for (int ch = 0; ch < 3; ch++) s[ch] += (c[box[i].at + k] >> (5 * ch)) & 31;
        uint32_t m = box[i].len ? (uint32_t)box[i].len : 1;
        pal[i] = (uint16_t)((s[0] + m / 2) / m | ((s[1] + m / 2) / m) << 5 | ((s[2] + m / 2) / m) << 10);
        if (!pal[i]) pal[i] = 0x0400;
    }
    return nb;
}

static int nearest(const uint16_t *pal, int n, uint16_t v) {
    /* remembered for the palette last asked about (a picture asks for each of its pixels) */
    static uint16_t last[256];
    static int lastn = -1;
    static int16_t memo[32768];
    if (n > 256) n = 256;
    if (n != lastn || memcmp(last, pal, (size_t)n * 2)) {
        memcpy(last, pal, (size_t)n * 2);
        lastn = n;
        memset(memo, 0xFF, sizeof memo);
    }
    if (memo[v & 0x7FFF] >= 0) return memo[v & 0x7FFF];
    int best = 0, bd = 1 << 30;
    for (int i = 0; i < n; i++) {
        int dr = (int)(pal[i] & 31) - (v & 31), dg = (int)((pal[i] >> 5) & 31) - ((v >> 5) & 31);
        int db = (int)((pal[i] >> 10) & 31) - ((v >> 10) & 31);
        int d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (pal[i] && d < bd) { bd = d; best = i; }
    }
    memo[v & 0x7FFF] = (int16_t)best;
    return best;
}

/* An HD picture's pixel that's about black where the original is
 * see-through: see-through too (an upscaled picture's soft edges and
 * ringing leave the black round a letter a little lit). */
static int near_black(const uint8_t *p) { return p[0] <= 24 && p[1] <= 24 && p[2] <= 24; }

static uint32_t index_at(const uint8_t *px, uint32_t bpp, size_t k) {   /* a 4/8-bit TIM's texel k (px: its pixel data) */
    return bpp == 8 ? px[k] : (px[k / 2] >> (k & 1) * 4) & 15;
}

static int dist15(uint16_t a, uint16_t b) {     /* as nearest weighs it */
    int dr = (int)(a & 31) - (b & 31), dg = (int)((a >> 5) & 31) - ((b >> 5) & 31), db = (int)((a >> 10) & 31) - ((b >> 10) & 31);
    return dr * dr * 3 + dg * dg * 4 + db * db * 2;
}

/* A picture (RGBA, w x h) into a TIM in the TIM's own format and size;
 * NULL, or why not. */
static void tim_size(const uint8_t *tim, uint32_t *w, uint32_t *h) {
    uint32_t flag = rd32(tim + 4), bpp = (uint32_t[]){4, 8, 16, 24}[flag & 3];
    const uint8_t *pix = flag & 8 ? tim + 8 + rd32(tim + 8) : tim + 8;
    *w = rd16(pix + 8) * 16 / bpp;
    *h = rd16(pix + 10);
}

static int tim_keep_palette;                    /* (picture_apply: the palette's place is another picture's too) */
static const char *tim_from_picture(uint8_t *tim, const uint8_t *img, uint32_t w, uint32_t h, const char **how) {
    /* the TIM: its palette (if any), then its pixels */
    uint32_t flag = rd32(tim + 4), bpp = (uint32_t[]){4, 8, 16, 24}[flag & 3];
    uint8_t *clut = flag & 8 ? tim + 8 : NULL;
    uint32_t cw = clut ? rd16(clut + 8) : 0, chs = clut ? rd16(clut + 10) : 0;
    uint8_t *pix = clut ? clut + rd32(clut) : tim + 8;
    uint32_t tw = rd16(pix + 8) * 16 / bpp, th = rd16(pix + 10);
    uint8_t *px = pix + 12;
    if (bpp == 24 || (bpp < 16 && (!clut || cw < (1u << bpp)))) return "the TIM's format isn't one this writes";
    /* what the original shows at each pixel (its 15-bit colour; 0: see-through) */
    uint8_t *row0 = clut ? clut + 12 : NULL;
    uint16_t *was = malloc((size_t)tw * th * 2);
    for (uint32_t k = 0; k < tw * th; k++) {
        uint32_t v;
        if (bpp == 16) v = rd16(px + k * 2);
        else v = rd16(row0 + index_at(px, bpp, k) * 2);
        was[k] = (uint16_t)v;
    }
    /* the picture at the TIM's size (nearest pixel when it's the same). A
     * bigger one's block of pixels: see-through when most of it is (alpha
     * under half, or about black where the original is see-through), else the average of its other pixels, so
     * an HD picture's soft edges neither cover the see-through round a
     * letter nor darken the letter's own edge. */
    uint32_t *rgba = malloc((size_t)tw * th * 4);
    for (uint32_t y = 0; y < th; y++)
        for (uint32_t x = 0; x < tw; x++) {
            uint32_t x0 = x * (uint32_t)w / tw, x1 = (x + 1) * (uint32_t)w / tw, y0 = y * (uint32_t)h / th, y1 = (y + 1) * (uint32_t)h / th;
            if (x1 <= x0) x1 = x0 + 1;
            if (y1 <= y0) y1 = y0 + 1;
            uint32_t s[4] = {0, 0, 0, 0}, m = 0, clear = 0, all = 0;
            int native_clear = was[y * tw + x] == 0;
            int big = (x1 - x0) * (y1 - y0) > 1;    /* an HD picture's block: about black counts (a picture at the TIM's size: black) */
            for (uint32_t yy = y0; yy < y1; yy++)
                for (uint32_t xx = x0; xx < x1; xx++, all++) {
                    const uint8_t *p = img + ((size_t)yy * w + xx) * 4;
                    if (p[3] < 128 || (native_clear && (big ? near_black(p) : !p[0] && !p[1] && !p[2]))) clear++;
                    else { for (int k = 0; k < 4; k++) s[k] += p[k]; m++; }
                }
            rgba[y * tw + x] = clear * 2 > all || !m ? 0 : (s[0] / m) | (s[1] / m) << 8 | (s[2] / m) << 16 | (s[3] / m) << 24;
        }
    uint16_t *col = malloc((size_t)tw * th * 2);  /* the new picture, 15-bit; 0 see-through */
    size_t opaque = 0;
    int same = 1;
    for (uint32_t k = 0; k < tw * th; k++) {
        uint32_t p = rgba[k];
        int clear = (p >> 24) < 128 || ((p & 0xFFFFFF) == 0 && was[k] == 0);
        col[k] = clear ? 0 : to15(p);
        opaque += !clear;
        if (same && !(col[k] == (was[k] & 0x7FFF) || (col[k] == 0x0400 && was[k] && !(was[k] & 0x7FFF)))) same = 0;
    }
    free(rgba);
    if (same) {                                  /* the picture as the disc has it: left as it is */
        free(col);
        free(was);
        *how = "as on the disc";
        return NULL;
    }
    uint16_t stp = 0;                            /* the original palette's semi-transparency bit, if all its colours have it */
    if (clut) {
        int with = 0, without = 0;
        for (uint32_t k = 0; k < cw; k++) {
            uint16_t v = rd16(row0 + k * 2);
            if (v & 0x7FFF) { if (v & 0x8000) with++; else without++; }
        }
        if (with && !without) stp = 0x8000;
    } else {
        int with = 0, without = 0;
        for (uint32_t k = 0; k < tw * th; k++)
            if (was[k] & 0x7FFF) { if (was[k] & 0x8000) with++; else without++; }
        if (with && !without) stp = 0x8000;
    }
    if (bpp == 16) {
        for (uint32_t k = 0; k < tw * th; k++) {     /* each pixel keeps its own semi-transparency bit */
            uint16_t v = col[k] == (was[k] & 0x7FFF) ? was[k] : col[k] ? (uint16_t)(col[k] | (was[k] ? was[k] & 0x8000 : stp)) : 0;
            wr16(px + k * 2, v);
        }
        *how = "16-bit";
    } else {
        int ncol = 1 << bpp;
        uint16_t pal[256];
        /* the original's see-through indices (by how much it uses each): a
         * game may draw the picture again through another palette where
         * only those are clear (the continue screen's second pass), so the
         * new picture's see-through stays on them */
        uint32_t uses[256] = {0};
        for (uint32_t k = 0; k < tw * th; k++)
            if (!(was[k] & 0x7FFF)) uses[index_at(px, bpp, k)]++;
        if (chs == 1 && !tim_keep_palette) {     /* a palette for this picture: entry 0 and those see-through */
            uint16_t *list = malloc((opaque ? opaque : 1) * 2), got_pal[256];
            size_t m = 0;
            for (uint32_t k = 0; k < tw * th; k++) if (col[k]) list[m++] = col[k];
            int slots = 0;
            for (int k = 1; k < ncol; k++) if (!uses[k]) slots++;
            int got = m && slots ? median_cut(list, m, got_pal, slots) : 0;
            free(list);
            for (int k = 0, g = 0; k < ncol; k++) pal[k] = k && !uses[k] && g < got ? got_pal[g++] : 0;
            for (int k = 0; k < ncol; k++) wr16(row0 + k * 2, pal[k] ? (uint16_t)(pal[k] | stp) : 0);
            *how = bpp == 8 ? "256 colours" : "16 colours";
        } else {                                 /* the TIM's own palettes kept */
            for (int k = 0; k < ncol; k++) pal[k] = rd16(row0 + k * 2) & 0x7FFF;
            *how = "its own palettes";
        }
        int clear = -1;                          /* see-through elsewhere: the one the original uses most, or the first */
        for (int k = 0; k < ncol; k++)
            if (uses[k] && !pal[k] && (clear < 0 || uses[k] > uses[clear])) clear = k;
        for (int k = 0; k < ncol && clear < 0; k++) if (!pal[k]) clear = k;
        int own = !(chs == 1 && !tim_keep_palette);  /* the disc's palettes: its indices mean something in the others */
        for (uint32_t k = 0; k < tw * th; k++) {
            int old = (int)index_at(px, bpp, k);
            int ix = col[k] ? nearest(pal, ncol, col[k])
                   : !(was[k] & 0x7FFF) && !pal[old] ? old : (clear >= 0 ? clear : nearest(pal, ncol, 0x0400));
            /* the original's index, when its colour is about as near (another with the same colour here
             * differs in the others) */
            if (own && col[k] && old != ix && pal[old] && dist15(pal[old], col[k]) <= dist15(pal[ix], col[k]) + 12) ix = old;
            if (bpp == 8) px[k] = (uint8_t)ix;
            else px[k / 2] = (uint8_t)((px[k / 2] & (k & 1 ? 0x0F : 0xF0)) | ix << (k & 1) * 4);
        }
    }
    free(col);
    free(was);
    return NULL;
}

/* TIMs a mod changed, as they'd be in VRAM: a quick save made before the
 * mod has the old pixels there (a font loaded once a game), so loading it
 * puts the new ones in where the old still are (modfs_state_loaded). */
/* (its pixels by their size: two enemies' skins, OBJ.DAT's types 11 and
 * 15, say 4 bytes more than their block holds) */
static uint32_t tim_len(const uint8_t *tim) {
    uint32_t flag = rd32(tim + 4), n = 8;
    if (flag & 8) n += rd32(tim + 8);
    return n + 12 + (uint32_t)rd16(tim + n + 8) * rd16(tim + n + 10) * 2;
}

/* The TIM's blocks (its palette, its pixels) before and after. */
static void vram_fix_add(const uint8_t *before, const uint8_t *after) {
    uint32_t flag = rd32(after + 4), o = 8;
    for (int b = 0; b < ((flag & 8) ? 2 : 1); b++) {
        uint32_t len = rd32(after + o), x = rd16(after + o + 4), y = rd16(after + o + 6), w = rd16(after + o + 8), h = rd16(after + o + 10);
        if (len == rd32(before + o) && w && h && x + w <= 1024 && y + h <= 512 && memcmp(before + o + 12, after + o + 12, (size_t)w * h * 2)) {
            vfix = realloc(vfix, (size_t)(nvfix + 1) * sizeof *vfix);
            VramFix *f = &vfix[nvfix++];
            *f = (VramFix){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h, malloc((size_t)w * h * 2), malloc((size_t)w * h * 2)};
            memcpy(f->was, before + o + 12, (size_t)w * h * 2);
            memcpy(f->now, after + o + 12, (size_t)w * h * 2);
        }
        o += len;
    }
}

static int modfs_hd_add(const uint8_t *tim, const uint8_t *img, uint32_t w, uint32_t h);

static int bmp_apply(const char *mod, const char *rel, const char *up, const char *path) {
    size_t i = 0;                                /* by name: map/MAP00_1.bmp, or .png, .jpg, .tga */
    const char *dot = strrchr(up, '.');
    size_t stem = dot ? (size_t)(dot - up) : strlen(up);
    if (!dot || !is_picture(dot)) return 0;
    for (; i < sizeof modfs_bmp / sizeof modfs_bmp[0]; i++)
        if (!strncmp(modfs_bmp[i].pc, up, stem) && !strcmp(modfs_bmp[i].pc + stem, ".BMP")) break;
    if (i == sizeof modfs_bmp / sizeof modfs_bmp[0]) return 0;
    int di = disc_index(modfs_bmp[i].disc);
    Touched *t = di >= 0 ? touch(di) : NULL;
    uint8_t *tim = t ? t->data + modfs_bmp[i].offset : NULL;
    if (!tim || (uint32_t)mz_crc32(0, tim, modfs_bmp[i].size) != modfs_bmp[i].crc) {
        /* it may be a picture an earlier mod changed: then the TIM's header is still the one expected */
        if (!tim || rd32(tim) != 0x10) {
            note("mods: %s/%s: the disc's %s isn't the one expected there: not used", mod, rel, modfs_bmp[i].disc);
            return 1;
        }
    }
    long n = 0;
    uint8_t *d = load(path, &n);
    int w, h, c;
    uint8_t *img = d ? stbi_load_from_memory(d, (int)n, &w, &h, &c, 4) : NULL;
    free(d);
    if (!img) {
        note("mods: %s/%s: couldn't read it as a picture: not used", mod, rel);
        return 1;
    }
    uint32_t tl = tim_len(tim);
    uint8_t *before = malloc(tl);
    if (before) memcpy(before, tim, tl);
    const char *how = "", *why = tim_from_picture(tim, img, (uint32_t)w, (uint32_t)h, &how);
    if (!why && before) vram_fix_add(before, tim);
    free(before);
    int hd = !why && modfs_hd_add(tim, img, (uint32_t)w, (uint32_t)h);
    stbi_image_free(img);
    if (why) {
        note("mods: %s/%s: %s: not used", mod, rel, why);
        return 1;
    }
    uint32_t tw = 0, th = 0;
    tim_size(tim, &tw, &th);
    note("mods: %s/%s: into %s's picture at %u (%ux%u, %s%s)", mod, rel, modfs_bmp[i].disc, modfs_bmp[i].offset, tw, th, how,
           hd ? ", with an HD replacement" : (uint32_t)w != tw || (uint32_t)h != th ? ", scaled to the PS1's size" : "");
    nused++;
    return 1;
}

/* Every picture of a disc file (TIMs as the game loads them: 4 or 8 bits
 * with a palette, or 16 bits), in order: PICTURES/<file>/<n>.png names
 * the n-th (extract writes them all). A picture in a packed block isn't
 * one of these (its block has its own names). */
/* Its length (tim_len's), 0 if none there. The pixels' block may say a
 * few bytes more than they take (tim_len). */
static uint32_t tim_at(const uint8_t *d, uint32_t n, uint32_t o) {
    if ((uint64_t)o + 20 > n || rd32(d + o) != 0x10) return 0;
    uint32_t flag = rd32(d + o + 4), p = o + 8;
    if (flag != 8 && flag != 9 && flag != 2) return 0;
    for (int part = flag & 8 ? 0 : 1; part < 2; part++) {
        if ((uint64_t)p + 12 > n) return 0;
        uint32_t len = rd32(d + p), x = rd16(d + p + 4), y = rd16(d + p + 6), w = rd16(d + p + 8), h = rd16(d + p + 10);
        uint32_t used = 12 + w * h * 2;
        if (!w || !h || x >= 1024 || y >= 512 || len < used || len > (part ? used + 4 : used) || used > (part ? 0x100000u : 0x20000u) ||
            (uint64_t)p + used > n) return 0;
        p += used;
    }
    return p - o;
}
static int file_pictures(const uint8_t *d, uint32_t n, uint32_t *off, int max) {
    int k = 0;
    for (uint32_t o = 0; o + 20 <= n && k < max;) {
        uint32_t len = tim_at(d, n, o);
        if (len) { off[k++] = o; o += (len + 3) & ~3u; }
        else o += 4;
    }
    return k;
}
static int packed_archive(int fi);

/* The rooms' models (HMD, in B/STGBGn.BIN) hold most of their textures
 * as an image primitive's (type 0x02000001, or 0x02000000 without
 * palettes), not as TIMs: its word after the type has bit 31, the
 * pictures' count (bits 16-30); then each one's rect (x, y, w, h), where
 * its pixels are in the image section (words), and with palettes the
 * palette's rect and where it is in the palette section. The two
 * sections are the primitive's header's (the word before its type count:
 * a header's place in words from the HMD's start, 0x50 0 there; the
 * header: its length, then the sections' places, bit 31 set). They come
 * after a file's TIMs, numbered on from them. */
typedef struct { uint32_t entry, pix, clut; } HmdPic;   /* (clut 0: none) */
static int hmd_pictures(const uint8_t *d, uint32_t n, HmdPic *out, int max) {
    int k = 0;
    for (uint32_t o = 12; o + 8 <= n && k < max; o += 4) {
        uint32_t type = rd32(d + o), c = rd32(d + o + 4), count = (c >> 16) & 0x7FFF, cl = type & 1, per = cl ? 24 : 12;
        if ((type & ~1u) != 0x02000000u || !(rd32(d + o - 4) >> 31) || !(c >> 31) || !count || count > 1024 ||
            (uint64_t)o + 8 + (uint64_t)count * per > n) continue;
        uint32_t hp = rd32(d + o - 8), sect[2] = {0, 0};
        int found = 0;
        for (uint32_t h = o - 16, back = 0; h < o && back < 0x400000 && !found; h -= 4, back += 4) {
            if (rd32(d + h) != 0x50 || rd32(d + h + 4) || (uint64_t)h + hp * 4ull + 12 > n) continue;
            const uint8_t *hd = d + h + hp * 4;
            if (rd32(hd) != 1 + cl) continue;
            found = 1;
            for (uint32_t j = 0; j <= cl; j++) {
                uint32_t w = rd32(hd + 4 + 4 * j);
                if (!(w >> 31)) found = 0;
                sect[j] = h + (w & 0x7FFFFFFF) * 4;
            }
            if (!h) break;
        }
        if (!found) continue;
        int first = k, good = 1;
        for (uint32_t i = 0; i < count && good && k < max; i++) {
            const uint8_t *e = d + o + 8 + i * per;
            uint32_t x = rd16(e), y = rd16(e + 2), w = rd16(e + 4), h = rd16(e + 6);
            uint64_t pix = sect[0] + (uint64_t)rd32(e + 8) * 4, clut = 0;
            good = w && h && x + w <= 1024 && y + h <= 512 && pix + (uint64_t)w * h * 2 <= n;
            if (good && cl) {
                uint32_t cx = rd16(e + 12), cy = rd16(e + 14), cw = rd16(e + 16), ch = rd16(e + 18);
                clut = sect[1] + (uint64_t)rd32(e + 20) * 4;
                good = (cw == 16 || cw == 256) && ch && cx + cw <= 1024 && cy + ch <= 512 && clut + (uint64_t)cw * ch * 2 <= n;
            }
            if (good) out[k++] = (HmdPic){(uint32_t)(e - d), (uint32_t)pix, (uint32_t)clut};
        }
        if (!good) k = first;
        else o += 4 + count * per;
    }
    return k;
}

/* A file's HMD pictures, found once (the files' copies stay where they are
 * while the mods go in). */
static int hmd_pictures_of(const uint8_t *d, uint32_t n, HmdPic **list) {
    static const uint8_t *cd;
    static uint32_t cn;
    static HmdPic *cl;
    static int ck;
    if (d != cd || n != cn) {
        free(cl);
        cl = malloc(4096 * sizeof *cl);
        ck = cl ? hmd_pictures(d, n, cl, 4096) : 0;
        cd = d;
        cn = n;
    }
    *list = cl;
    return ck;
}

/* An HMD picture as a TIM of its own (malloc'd), for what works on TIMs;
 * hmd_put puts its palette and pixels back. */
static uint8_t *hmd_tim(const uint8_t *d, const HmdPic *p) {
    const uint8_t *e = d + p->entry;
    uint32_t w = rd16(e + 4), h = rd16(e + 6), cw = p->clut ? rd16(e + 16) : 0, ch = p->clut ? rd16(e + 18) : 0;
    uint32_t cl = p->clut ? 12 + cw * ch * 2 : 0, pl = 12 + w * h * 2;
    uint8_t *t = malloc(8 + cl + pl);
    if (!t) return NULL;
    wr32(t, 0x10);
    wr32(t + 4, !p->clut ? 2 : cw == 16 ? 8 : 9);
    if (p->clut) {
        wr32(t + 8, cl);
        memcpy(t + 12, e + 12, 8);
        memcpy(t + 20, d + p->clut, cl - 12);
    }
    wr32(t + 8 + cl, pl);
    memcpy(t + 12 + cl, e, 8);
    memcpy(t + 20 + cl, d + p->pix, pl - 12);
    return t;
}
static void hmd_put(uint8_t *d, const HmdPic *p, const uint8_t *t) {
    uint32_t cl = p->clut ? rd32(t + 8) : 0;
    if (p->clut) memcpy(d + p->clut, t + 20, cl - 12);
    memcpy(d + p->pix, t + 20 + cl, rd32(t + 8 + cl) - 12);
}

/* Where palette p of a TIM's CLUT is (16 or 256 colours each; a row holds
 * several when it's wide enough), and how many it has. NULL past the end. */
static const uint8_t *tim_palette(const uint8_t *tim, uint32_t p, uint32_t *count) {
    uint32_t flag = rd32(tim + 4), bpp = (uint32_t[]){4, 8, 16, 24}[flag & 3];
    if (count) *count = 0;
    if (bpp >= 16 || !(flag & 8)) return NULL;
    const uint8_t *clut = tim + 8;
    uint32_t colors = bpp == 4 ? 16 : 256, cw = rd16(clut + 8), rows = rd16(clut + 10);
    if (cw < colors) return NULL;
    uint32_t per_row = cw % colors ? 1 : cw / colors;
    if (count) *count = per_row * rows;
    if (p >= per_row * rows) return NULL;
    return clut + 12 + (size_t)(p / per_row) * cw * 2 + (size_t)(p % per_row) * colors * 2;
}

static const uint8_t *hd_original_tim;           /* (picture_apply: the TIM before the picture went in) */
typedef struct { char *mod, *rel, *up, *path; } Variant;
static Variant *variants;
static int nvariants, variants_now;
static int picture_apply(const char *mod, const char *rel, const char *up, const char *path);
static int modfs_hd_register(const uint8_t *tim, uint32_t W, uint32_t H, const uint32_t *keys, uint32_t **images, uint32_t n);

/* PICTURES/<file>/<n>-<k>.png: picture n as the game shows it through its
 * palette k, at 2x or more; the palette's colours are the game's. */
static int variant_apply(const char *mod, const char *rel, const char *path, const char *file, unsigned idx, const uint8_t *tim, unsigned palk) {
    uint32_t np = 0;
    const uint8_t *pal = tim_palette(tim, palk, &np);
    if (!pal) {
        note("mods: %s/%s: %s's picture %u has %u palette%s, so no palette %u: not used", mod, rel, file, idx, np ? np : 1, np == 1 ? "" : "s", palk);
        return 1;
    }
    uint32_t tw = 0, th = 0;
    tim_size(tim, &tw, &th);
    long n = 0;
    uint8_t *d = load(path, &n);
    int w, h, c;
    uint8_t *img = d ? stbi_load_from_memory(d, (int)n, &w, &h, &c, 4) : NULL;
    free(d);
    if (!img) { note("mods: %s/%s: couldn't read it as a picture: not used", mod, rel); return 1; }
    uint32_t k = tw && th ? ((uint32_t)w / tw < (uint32_t)h / th ? (uint32_t)w / tw : (uint32_t)h / th) : 0;
    extern size_t g_hd_budget;
    uint64_t pixels = (uint64_t)k * tw * k * th;
    if (k < 2 || pixels > g_hd_budget / 4) {
        stbi_image_free(img);
        note("mods: %s/%s: a picture for palette %u is HD only: give it at 2x %s's picture %u (%ux%u) or more: not used", mod, rel, palk, file, idx, tw, th);
        return 1;
    }
    uint32_t W = k * tw, H = k * th, *px = malloc((size_t)pixels * 4);
    if (!px) { stbi_image_free(img); return 1; }
    for (uint32_t yy = 0; yy < H; yy++) for (uint32_t xx = 0; xx < W; xx++) {
        const uint8_t *p = img + ((size_t)((uint64_t)yy * h / H) * w + (size_t)((uint64_t)xx * w / W)) * 4;
        px[(size_t)yy * W + xx] = p[3] < 128 ? 0 : p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
    }
    stbi_image_free(img);
    uint32_t colors = (rd32(tim + 4) & 3) == 0 ? 16 : 256, key = (uint32_t)mz_crc32(0, pal, (size_t)colors * 2);
    if (!modfs_hd_register(tim, W, H, &key, &px, 1)) { free(px); return 1; }
    note("mods: %s/%s: HD for %s's picture %u through its palette %u (%ux%u)", mod, rel, file, idx, palk, W, H);
    nused++;
    return 1;
}

static void variants_done(void) {
    variants_now = 1;
    for (int i = 0; i < nvariants; i++) {
        Variant *v = &variants[i];
        if (v->mod && v->rel && v->up && v->path) picture_apply(v->mod, v->rel, v->up, v->path);
        free(v->mod); free(v->rel); free(v->up); free(v->path);
    }
    free(variants);
    variants = NULL;
    nvariants = variants_now = 0;
}

static int picture_twins(const char *mod, const char *rel, int fi, const uint8_t *before, const uint8_t *tim, uint32_t tl,
                         const uint8_t *img, uint32_t w, uint32_t h);
static int pack_picture_apply(const char *mod, const char *rel, const char *path, const char *file, unsigned a, unsigned idx, unsigned palk);

static int picture_apply(const char *mod, const char *rel, const char *up, const char *path) {
    if (strncmp(up, "PICTURES/", 9)) return 0;
    const char *slash = strrchr(up, '/'), *dot = strrchr(up, '.');
    char file[256];
    unsigned idx, palk = 0;
    char rest[16] = "", prest2[8] = "";
    int ok = dot && is_picture(dot) && slash - (up + 9) > 0 && slash - (up + 9) < (int)sizeof file &&
        sscanf(slash + 1, "%u%15s", &idx, rest) == 2;
    if (ok && rest[0] == '-')                    /* <n>-<k>.png: its look through palette k (HD only) */
        ok = sscanf(rest + 1, "%u%7s", &palk, prest2) == 2 && palk > 0 && !strcasecmp(prest2, dot);
    else ok = ok && !strcasecmp(rest, dot);
    if (!ok) {
        note("mods: %s/%s: name it PICTURES/<disc file>/<number>.png (or <number>-<palette>.png), as extract does: not used", mod, rel);
        return 1;
    }
    if (palk && !variants_now) {                 /* after every picture, so its pixels are the ones the game uploads */
        Variant *v = realloc(variants, (size_t)(nvariants + 1) * sizeof *v);
        if (!v) return 1;
        variants = v;
        variants[nvariants++] = (Variant){strdup(mod), strdup(rel), strdup(up), strdup(path)};
        return 1;
    }
    memcpy(file, up + 9, (size_t)(slash - (up + 9)));
    file[slash - (up + 9)] = 0;
    char *sub = strrchr(file, '/');              /* PICTURES/<file>/<block>-<part>/<n>.png: inside a packed block */
    unsigned pb = 0, pk = 0;
    {   /* PICTURES/<file>/pack<a>/<n>.png: in a packed archive of pictures (modfs_diary.inc) */
        unsigned pa;
        char prest3[4];
        if (sub && !strncasecmp(sub + 1, "pack", 4) && sscanf(sub + 5, "%u%3s", &pa, prest3) == 1) {
            *sub = 0;
            return pack_picture_apply(mod, rel, path, file, pa, idx, palk);
        }
    }
    char prest[4];
    Packed *pp = NULL;
    if (sub && sscanf(sub + 1, "%u-%u%3s", &pb, &pk, prest) == 2) *sub = 0;
    else sub = NULL;
    int fi = disc_index(file);
    Touched *t = fi >= 0 ? touch(fi) : NULL;
    uint8_t *data = t ? t->data : NULL;
    uint32_t dn = t ? t->nsec * 2048 : 0;
    if (sub) {
        pp = t && packed_archive(fi) ? packed_get(fi, pb) : NULL;
        data = pp ? packed_part(pp, (int)pk, &dn) : NULL;
        if (!data) dn = 0;
        snprintf(file + strlen(file), sizeof file - strlen(file), " block %u part %u", pb, pk);
    }
    static uint32_t off[4096];
    int count = data ? file_pictures(data, dn, off, 4096) : 0;
    HmdPic *hp = NULL;
    int nh = data && !sub ? hmd_pictures_of(data, dn, &hp) : 0;
    if (!data || (int)idx >= count + nh) {
        note("mods: %s/%s: %s has no picture %u (extract shows its pictures): not used", mod, rel, file, idx);
        return 1;
    }
    const HmdPic *own = (int)idx < count ? NULL : &hp[idx - count];
    uint8_t *tim = own ? hmd_tim(data, own) : data + off[idx];
    if (!tim) return 1;
    if (palk) {
        int r = variant_apply(mod, rel, path, file, idx, tim, palk);
        if (own) free(tim);
        return r;
    }
    int shared = -1;                             /* another picture whose palette goes to the same place */
    if (rd32(tim + 4) & 8) {
        for (int k = 0; k < count && shared < 0; k++)
            if (k != (int)idx && (rd32(data + off[k] + 4) & 8) && rd32(data + off[k] + 12) == rd32(tim + 12)) shared = k;
        for (int k = 0; k < nh && shared < 0; k++)
            if (count + k != (int)idx && hp[k].clut && rd32(data + hp[k].entry + 12) == rd32(tim + 12)) shared = count + k;
    }
    long n = 0;
    uint8_t *d = load(path, &n);
    int w, h, c;
    uint8_t *img = d ? stbi_load_from_memory(d, (int)n, &w, &h, &c, 4) : NULL;
    free(d);
    if (!img) {
        note("mods: %s/%s: couldn't read it as a picture: not used", mod, rel);
        if (own) free(tim);
        return 1;
    }
    uint32_t tl = tim_len(tim);
    uint8_t *before = malloc(tl);
    if (before) memcpy(before, tim, tl);
    tim_keep_palette = shared >= 0;
    const char *how = "", *why = tim_from_picture(tim, img, (uint32_t)w, (uint32_t)h, &how);
    tim_keep_palette = 0;
    if (!why && before) vram_fix_add(before, tim);
    hd_original_tim = before;
    int hd = !why && modfs_hd_add(tim, img, (uint32_t)w, (uint32_t)h);
    hd_original_tim = NULL;
    int twins = !why && before && !sub && !own && packed_archive(fi) ? picture_twins(mod, rel, fi, before, tim, tl, img, (uint32_t)w, (uint32_t)h) : 0;
    free(before);
    stbi_image_free(img);
    if (own && !why) hmd_put(data, own, tim);
    uint32_t tw = 0, th = 0;
    tim_size(tim, &tw, &th);
    if (own) free(tim);
    if (why) { note("mods: %s/%s: %s: not used", mod, rel, why); return 1; }
    if (pp) {                                    /* packed again at the end (packs_done) */
        char what[400];
        snprintf(what, sizeof what, "%s/%s", mod, rel);
        packed_note(pp, (int)pk, what);
    }
    char shares[160] = "";
    if (shared >= 0 && !hd)
        snprintf(shares, sizeof shares, "; its palette is picture %d's too, so its colours stay: give it at 2x or more for any colour", shared);
    char twinned[64] = "";
    if (twins) snprintf(twinned, sizeof twinned, "; and into %d packed block%s with the same picture", twins, twins == 1 ? "" : "s");
    note("mods: %s/%s: into %s's picture %u (%ux%u, %s%s%s%s)", mod, rel, file, idx, tw, th, how,
         hd ? ", with an HD replacement" : (uint32_t)w != tw || (uint32_t)h != th ? ", scaled to the PS1's size" : "", shares, twinned);
    nused++;
    return 1;
}

/* HD keeps the native upload and palette identities. With multiple
 * CLUT rows, the authored picture represents row zero: retain its palette
 * indices at high resolution and map them through each original row.
 * A green/red UI font must not reuse the row-zero colour image. */
static void hd_recolour_add(const uint8_t *tim, const uint32_t *keys, uint32_t npal, uint32_t own_rows, const uint8_t *extra, uint32_t colors,
                            const int16_t *imap, uint32_t k);
static int modfs_hd_add_banks(const uint8_t *tim, const uint8_t *img, uint32_t w, uint32_t h, const uint8_t *extra, uint32_t extra_rows) {
    uint32_t flag = rd32(tim + 4), bpp = (uint32_t[]){4, 8, 16, 24}[flag & 3];
    const uint8_t *clut = flag & 8 ? tim + 8 : NULL;
    if (bpp == 24 || (bpp < 16 && !clut)) return 0;
    const uint8_t *pix = clut ? clut + rd32(clut) : tim + 8;
    uint32_t tw = rd16(pix + 8) * 16 / bpp, th = rd16(pix + 10), ww = rd16(pix + 8);
    uint32_t own_rows = 1, cw = clut ? rd16(clut + 8) : 0;
    if (bpp < 16) tim_palette(tim, 0, &own_rows);   /* every palette, several to a row too */
    if (bpp == 16) extra_rows = 0;
    uint32_t npal = own_rows + extra_rows;
    uint32_t colors = bpp == 4 ? 16 : 256;
    if (!tw || !th || !npal || (bpp < 16 && cw < colors)) return 0;
    uint32_t k = w / tw < h / th ? w / tw : h / th;
    if (k < 2) return 0;
    uint32_t W = k * tw, H = k * th, x = rd16(pix + 4), y = rd16(pix + 6);
    extern size_t g_hd_budget;
    uint64_t pixels = (uint64_t)W * H;
    if (W > INT32_MAX || H > INT32_MAX || pixels > SIZE_MAX / 4 / npal || pixels > g_hd_budget / 4 / npal || x + ww > 1024 || y + th > 512) return 0;
    uint32_t **images = calloc(npal, sizeof *images), *keys = calloc(npal, sizeof *keys);
    if (!images || !keys) { free(images); free(keys); return 0; }
    uint16_t source_pal[256];
    if (bpp < 16) for (uint32_t i = 0; i < colors; i++) source_pal[i] = rd16(clut + 12 + i * 2);
    /* Several palettes: each HD pixel's index, the same through every one.
     * Match the native converter's transparency rule (STP black is
     * opaque). An unchanged native index is kept, and so is the original's
     * when its colour is about as near (two colours alike in row zero may
     * differ in another row); else the nearest of the indices the texels
     * round it use (a soft edge between a letter and its outline stays in
     * the letter's ramp: elsewhere in row zero, colours that aren't the
     * letter's in other rows), or of any where those are all see-through
     * (something drawn anew). */
    int16_t *imap = npal > 1 ? malloc((size_t)W * H * sizeof *imap) : NULL;
    if (npal > 1 && !imap) { free(images); free(keys); return 0; }
    for (uint32_t yy = 0; npal > 1 && yy < H; yy++) for (uint32_t xx = 0; xx < W; xx++) {
        uint32_t sx = (uint32_t)((uint64_t)xx * w / W), sy = (uint32_t)((uint64_t)yy * h / H), tx = xx / k, ty = yy / k;
        const uint8_t *p = img + ((size_t)sy * w + sx) * 4;
        uint32_t rgba = p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16;
        uint32_t ni = index_at(pix + 12, bpp, (size_t)ty * tw + tx);
        uint16_t native = source_pal[ni], colour = to15(rgba);
        int index;
        if (p[3] < 128 || (!native && near_black(p))) index = -1;
        else if (colour == (native & 0x7FFF) || (!rgba && native == 0x8000)) index = (int)ni;
        else {
            int best = -1, bd = 0;
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                int x2 = (int)tx + dx, y2 = (int)ty + dy;
                if (x2 < 0 || y2 < 0 || x2 >= (int)tw || y2 >= (int)th) continue;
                uint32_t c = index_at(pix + 12, bpp, (size_t)y2 * tw + (uint32_t)x2);
                if (!source_pal[c]) continue;
                int d = dist15(source_pal[c], colour);
                if (best < 0 || d < bd) { best = (int)c; bd = d; }
            }
            index = best >= 0 ? best : nearest(source_pal, (int)colors, colour);
            if (index != (int)ni && native && dist15(native, colour) <= dist15(source_pal[index], colour) + 12) index = (int)ni;
        }
        imap[(size_t)yy * W + xx] = (int16_t)index;
    }
    for (uint32_t row = 0; row < npal; row++) {
        const uint8_t *pal = bpp < 16 ? (row < own_rows ? tim_palette(tim, row, NULL) : extra + (size_t)(row - own_rows) * colors * 2) : NULL;
        keys[row] = pal ? (uint32_t)mz_crc32(0, pal, (size_t)colors * 2) : 0;
        int duplicate = 0;
        for (uint32_t j = 0; j < row; j++) if (keys[j] == keys[row]) duplicate = 1;
        if (duplicate) continue;
        uint32_t *px = images[row] = malloc((size_t)W * H * 4);
        if (!px) { for (uint32_t j = 0; j < row; j++) free(images[j]); free(images); free(keys); free(imap); return 0; }
        for (uint32_t yy = 0; yy < H; yy++) for (uint32_t xx = 0; xx < W; xx++) {
            uint32_t sx = (uint32_t)((uint64_t)xx * w / W), sy = (uint32_t)((uint64_t)yy * h / H), tx = xx / k, ty = yy / k, v;
            const uint8_t *p = img + ((size_t)sy * w + sx) * 4;
            uint32_t rgba = p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16;
            if (npal > 1) {
                int index = imap[(size_t)yy * W + xx];
                v = index < 0 ? 0 : rd16(pal + index * 2);
                uint32_t r = (v & 31) << 3, g = ((v >> 5) & 31) << 3, b = ((v >> 10) & 31) << 3;
                rgba = (r | r >> 5) | (g | g >> 5) << 8 | (b | b >> 5) << 16;
            } else if (bpp == 16) v = rd16(pix + 12 + 2 * ((size_t)ty * tw + tx));
            else v = rd16(pal + 2 * index_at(pix + 12, bpp, (size_t)ty * tw + tx));
            /* See-through where the picture is, or black on the PS1's
             * see-through (how a picture without alpha gives it): not
             * wherever the PS1's texel is, which cut an HD letter or edge
             * to the original's outline. */
            int clear = !v && (npal > 1 || near_black(p));
            px[(size_t)yy * W + xx] = rgba | (clear ? 0 : (uint32_t)p[3] << 24);
        }
    }
    int ok = modfs_hd_register(tim, W, H, keys, images, npal);
    if (!ok) for (uint32_t row = 0; row < npal; row++) free(images[row]);
    else if (bpp < 16) hd_recolour_add(tim, keys, npal, own_rows, extra, colors, imap, k);
    free(imap);
    free(images); free(keys);
    return ok;
}

/* For palettes the game sets as it plays: every palette the picture was
 * made through, and the disc's own (with the disc's indices) when the
 * picture's were made anew. */
/* imap: several palettes' HD pixels' indices (k times the TIM's size; -1
 * see-through): then recoloured pixel by pixel through their own index,
 * not the texel's (an edge pixel in the outline's colour inside a letter's
 * texel would take the letter's change). */
static void hd_recolour_add(const uint8_t *tim, const uint32_t *keys, uint32_t npal, uint32_t own_rows, const uint8_t *extra, uint32_t colors,
                            const int16_t *imap, uint32_t k) {
    const uint8_t *pix = tim + 8 + rd32(tim + 8);
    uint32_t bpp = colors == 16 ? 4 : 8, ww = rd16(pix + 8), tw = ww * 16 / bpp, th = rd16(pix + 10);
    const uint8_t *opix = NULL;
    uint32_t onp = 0;
    if (hd_original_tim && rd32(hd_original_tim + 4) == rd32(tim + 4)) {
        const uint8_t *o = hd_original_tim + 8 + rd32(hd_original_tim + 8);
        if (rd16(o + 8) == ww && rd16(o + 10) == th) { opix = o; tim_palette(hd_original_tim, 0, &onp); }
    }
    RecolourPal *pals = calloc(npal + onp, sizeof *pals);
    uint8_t *ni = malloc((size_t)tw * th), *oni = opix ? malloc((size_t)tw * th) : NULL;
    if (!pals || !ni || (opix && !oni)) { free(pals); free(ni); free(oni); return; }
    for (uint32_t i = 0; i < tw * th; i++) {
        ni[i] = (uint8_t)index_at(pix + 12, bpp, i);
        if (oni) oni[i] = (uint8_t)index_at(opix + 12, bpp, i);
    }
    int n = 0;
    for (uint32_t row = 0; row < npal; row++) {
        const uint8_t *pal = row < own_rows ? tim_palette(tim, row, NULL) : extra + (size_t)(row - own_rows) * colors * 2;
        if (!pal) continue;
        pals[n].base_key = keys[row];
        for (uint32_t i = 0; i < colors; i++) pals[n].pal[i] = rd16(pal + i * 2);
        n++;
    }
    int differs = oni && memcmp(oni, ni, (size_t)tw * th);
    for (uint32_t q = 0; q < onp; q++) {         /* the disc's palettes, unless they're already there */
        const uint8_t *pal = tim_palette(hd_original_tim, q, NULL);
        if (!pal) continue;
        RecolourPal *c = &pals[n];
        c->base_key = keys[q < own_rows ? q : 0];
        c->orig = differs;
        for (uint32_t i = 0; i < colors; i++) c->pal[i] = rd16(pal + i * 2);
        int known = 0;
        for (int j = 0; j < n && !known; j++) known = !memcmp(pals[j].pal, c->pal, colors * 2);
        if (!known) n++;
    }
    uint32_t mw = tw, mh = th;
    if (imap) {                                  /* the HD pixels' own indices (see-through ones: their texel's) */
        mw = tw * k; mh = th * k;
        uint8_t *hni = malloc((size_t)mw * mh), *honi = differs ? malloc((size_t)mw * mh) : NULL;
        if (!hni || (differs && !honi)) { free(hni); free(honi); free(pals); free(ni); free(oni); return; }
        for (uint32_t y = 0; y < mh; y++)
            for (uint32_t x = 0; x < mw; x++) {
                size_t i = (size_t)y * mw + x, t = (size_t)(y / k) * tw + x / k;
                hni[i] = imap[i] >= 0 ? (uint8_t)imap[i] : ni[t];
                if (honi) honi[i] = oni[t];
            }
        free(ni); free(oni);
        ni = hni; oni = honi;
    }
    texpack_add_recolour((uint32_t)mz_crc32(0, pix + 12, (size_t)ww * th * 2), (int)colors, (int)mw, (int)mh, ni, differs ? oni : NULL, n, pals);
    free(pals); free(ni); free(oni);
}


/* Images (one per palette key) for a TIM's upload, kept by the texture pack. */
static int modfs_hd_register(const uint8_t *tim, uint32_t W, uint32_t H, const uint32_t *keys, uint32_t **images, uint32_t npal) {
    const uint8_t *pix = rd32(tim + 4) & 8 ? tim + 8 + rd32(tim + 8) : tim + 8;
    uint32_t th = rd16(pix + 10), ww = rd16(pix + 8), x = rd16(pix + 4), y = rd16(pix + 6);
    if (x + ww > 1024 || y + th > 512) return 0;
    uint32_t hash = (uint32_t)mz_crc32(0, pix + 12, (size_t)ww * th * 2);
    int found = 0;
    for (int i = 0; i < nmod_hd_rects; i++) {
        ModHdRect *r = &mod_hd_rects[i];
        if (r->x == x && r->y == y && r->w == ww && r->h == th && r->hash == hash) found = 1;
    }
    if (!found) {
        ModHdRect *r = realloc(mod_hd_rects, (size_t)(nmod_hd_rects + 1) * sizeof *r);
        if (!r) return 0;
        mod_hd_rects = r;
        mod_hd_rects[nmod_hd_rects++] = (ModHdRect){(uint16_t)x, (uint16_t)y, (uint16_t)ww, (uint16_t)th, hash};
    }
    void texpack_add_image(uint32_t hash, uint32_t pal, int w, int h, uint32_t *px);
    for (uint32_t row = 0; row < npal; row++) if (images[row]) texpack_add_image(hash, keys[row], (int)W, (int)H, images[row]);
    return 1;
}

static int modfs_hd_add(const uint8_t *tim, const uint8_t *img, uint32_t w, uint32_t h) {
    return modfs_hd_add_banks(tim, img, w, h, NULL, 0);
}

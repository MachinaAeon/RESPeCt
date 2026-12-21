/* RESPeCt's own title picture and its moving version (art/title_art.jpg,
 * art/title_video.mpg: made for the port, nothing of Capcom's) and the
 * lettering's font, built into the program. The video is MPEG-1, played
 * with pl_mpeg (third_party/pl_mpeg, MIT). */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg/pl_mpeg.h"
#pragma GCC diagnostic pop

__asm__(".section .rodata\n"
        ".balign 16\n"
        ".globl respect_title_art\n"
        "respect_title_art:\n"
        ".incbin \"art/title_art.jpg\"\n"
        ".globl respect_title_art_end\n"
        "respect_title_art_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_title_font\n"
        "respect_title_font:\n"
        ".incbin \"art/Anton-Regular.ttf\"\n"
        ".globl respect_title_font_end\n"
        "respect_title_font_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_serif\n"
        "respect_serif:\n"
        ".incbin \"art/PTSerif-Regular.ttf\"\n"
        ".globl respect_serif_end\n"
        "respect_serif_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_serif_bold\n"
        "respect_serif_bold:\n"
        ".incbin \"art/PTSerif-Bold.ttf\"\n"
        ".globl respect_serif_bold_end\n"
        "respect_serif_bold_end:\n"
        ".byte 0\n"
        ".balign 16\n"
        ".globl respect_title_video\n"
        "respect_title_video:\n"
        ".incbin \"art/title_video.mpg\"\n"
        ".globl respect_title_video_end\n"
        "respect_title_video_end:\n"
        ".byte 0\n"
        ".text\n");

extern const uint8_t respect_title_art[], respect_title_art_end[];
extern const uint8_t respect_title_font[], respect_title_font_end[];

/* The title's lettering: Anton (SIL Open Font License, art/Anton-OFL.txt). */
const uint8_t *title_font_data(size_t *n) {
    *n = (size_t)(respect_title_font_end - respect_title_font);
    return respect_title_font;
}

const uint8_t *title_art_data(size_t *n) {
    *n = (size_t)(respect_title_art_end - respect_title_art);
    return respect_title_art;
}

extern const uint8_t respect_title_video[], respect_title_video_end[];

/* The title video, looping: the picture `seconds` on from the last call,
 * as RGBA (bgr: BGRA) in a buffer of its own. 1 = a new picture in *px,
 * 0 = the same one, -1 = no video (the still picture then). */
static plm_t *plm;
static uint8_t *vbuf;
static int vw, vh, vbgr, vnew, vfailed;
static void on_frame(plm_t *p, plm_frame_t *f, void *user) {
    (void)p; (void)user;
    if (vbgr) plm_frame_to_bgra(f, vbuf, vw * 4);
    else plm_frame_to_rgba(f, vbuf, vw * 4);
    vnew = 1;
}
int title_video_frame(double seconds, int bgr, const uint8_t **px, int *w, int *h) {
    if (vfailed) return -1;
    if (!plm) {
        plm = plm_create_with_memory((uint8_t *)respect_title_video, (size_t)(respect_title_video_end - respect_title_video), 0);
        if (!plm || !plm_get_num_video_streams(plm) || plm_get_width(plm) <= 0) { vfailed = 1; return -1; }
        vw = plm_get_width(plm);
        vh = plm_get_height(plm);
        vbuf = calloc((size_t)vw * vh, 4);
        if (!vbuf) { vfailed = 1; return -1; }
        vbgr = bgr;
        plm_set_audio_enabled(plm, 0);
        plm_set_loop(plm, 1);
        plm_set_video_decode_callback(plm, on_frame, NULL);
        seconds = 1.0 / 30;                      /* (the first picture at once) */
    }
    if (seconds > 0.1) seconds = 0.1;            /* (after a pause: carry on, don't race) */
    if (seconds > 0) plm_decode(plm, seconds);
    *px = vbuf;
    *w = vw;
    *h = vh;
    int n = vnew;
    vnew = 0;
    return n;
}

extern const uint8_t respect_serif[], respect_serif_end[], respect_serif_bold[], respect_serif_bold_end[];

/* The inventory's lettering: PT Serif (SIL Open Font License, art/PTSerif-OFL.txt). */
const uint8_t *inv_serif_data(size_t *n, int bold) {
    *n = bold ? (size_t)(respect_serif_bold_end - respect_serif_bold) : (size_t)(respect_serif_end - respect_serif);
    return bold ? respect_serif_bold : respect_serif;
}

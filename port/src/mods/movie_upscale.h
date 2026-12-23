/* Mods menu, "Build the HD movies mod": see movie_upscale.c. */
#ifndef MOVIE_UPSCALE_H
#define MOVIE_UPSCALE_H
#include <stddef.h>

/* Starts it on a thread of its own: disc, the image being played; base,
 * the program's folder with its last separator. 0 and why if it can't. */
int movie_upscale_start(const char *disc, const char *base, char *why, size_t wn);
void movie_upscale_stop(void);                       /* asks it to stop: what's done is kept, and it goes on from there */
int movie_upscale_running(void);
void movie_upscale_label(char *out, size_t n);       /* the menu's button: "Build", "Stop (34%, 5 min left)" */
int movie_upscale_news(char *out, size_t n);         /* once a frame: 1 and a message to show, when there's one */

#endif

/* A language mod's own files over a builder's (pal_bundle.c). */
#ifndef PAL_BUNDLE_H
#define PAL_BUNDLE_H
#include "pal_disc.h"

/* The exe's resource `resource` (or the file the environment variable env
 * names) put into out_dir, from the disc d's files and the ones already
 * there; 0 and why if it can't. */
int pal_bundle_apply(int resource, const char *env, Disc *d, const char *out_dir, char *why, size_t wn);

#endif

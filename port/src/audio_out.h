/* The sound on its way to the device: see audio_out.c. */
#ifndef AUDIO_OUT_H
#define AUDIO_OUT_H
#include <stdint.h>
#define AOUT_RATE 44100
void aout_push(const int16_t *s, int n);         /* the game: n stereo frames more */
int aout_level(void);                            /* frames not played yet */
int aout_low(void);                              /* so few that it's played slower: the game's behind */
void aout_pull(int16_t *dst, int n);             /* the device (its own thread): always n frames */
typedef struct {
    unsigned gaps;                               /* times it ran out */
    unsigned silent, slowed;                     /* frames of silence in them; frames played slowed down */
    unsigned slowest;                            /* the slowest speed, in percent (100: never slowed) */
    unsigned dropped;                            /* frames thrown away, the buffer full */
} AoutStats;
void aout_stats(AoutStats *st);                  /* since the last time */
/* The log's side, for both front ends. A frame's times, in ms: the game, the
 * picture, the rest of the frame's work, all of it with its wait. */
void aout_frame(double game, double picture, double rest, double whole);
void aout_waited(const char *what, double ms);   /* the game stood still for this (HD textures) */
int aout_report(unsigned *device_gaps);          /* every frame, with the device's own gaps (counted from 0 again after a log period); 1: a period with gaps ended, 2: the device's among them */
void aout_quiet(void);                           /* a skip by a setting: a gap at its end isn't trouble */
double aout_speed(void);                         /* the game's speed in what was last logged, 1: full */
#endif

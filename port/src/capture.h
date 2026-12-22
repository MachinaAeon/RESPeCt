/* The last few seconds kept, for a report (capture.c). */
#ifndef CAPTURE_H
#define CAPTURE_H
#include "render.h"
#define CAP_W 640
#define CAP_H 480
int capture_on(void);
int capture_due(double now);                     /* time for another picture */
void capture_picture(const uint32_t *bgrx, int w, int h, float smooth);
void capture_prim(const RPrim *p, const uint8_t how[3], int near_cut, uint32_t near_obj);
int capture_save(const char *dir);
#endif

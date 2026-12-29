/* Exploding heads (the port's setting; off: the game as it was sold, where
 * nothing comes off).
 *
 * A zombie's head is two hit boxes on one bone: part 1 (kind 1), all of it,
 * and part 0 (kind 0), a spot on the forehead a tenth as high, which kills
 * at once whatever the gun. The head bursts when a shot at either kills.
 *
 * The game has the beginnings of it: a zombie's work block has a "head shot
 * off" (+0x1C) that nothing sets, and code each frame for it (zombie.c,
 * n_zombie_UpdateLostHead). Here it's set then, to
 * HEAD_BURST and the body part, so a quick save keeps it. The model is one
 * skin over its bones: the head's bone is made nothing (its matrix 0) each
 * time the matrices are worked out, which draws the head in to a point at
 * the neck, closed; and the game's own blood and flying chunks come from
 * where it was, for a moment. */
#include "enemprog.h"

int g_exploding_heads;                               /* the setting */

#define HEAD_BURST   0x100                           /* + the part */
#define FX_BLOOD     0x800987F8u                     /* x, y, z, enemy (its colour) */
#define FX_CHUNKS    0x80099A60u                     /* x, y, z */
#define SPURT        18                              /* frames of blood after it */
#define HEAD_UP      (-90)                           /* the head's middle over its bone */

/* The bones made nothing: a zombie's program notes its own each frame. */
static struct { u32 e, w, part, bone; } gone[32];
static int ngone;

void port_heads_hide(void) {                         /* before a chain of bones is multiplied out */
    for (int i = 0; i < ngone; i++) {
        /* (still that zombie: the rooms load over each other) */
        if (GV(s32, gone[i].w + 0x1C) != (s32)(HEAD_BURST | gone[i].part) || EN_BODY_OBJ(gone[i].e, gone[i].part) != gone[i].bone) {
            gone[i--] = gone[--ngone];
            continue;
        }
        for (u32 k = 0; k < 5; k++) MEM_W32(gone[i].bone + 4 + k * 4, 0);   /* coord's 3x3 */
    }
}

static void blood(u32 e, u32 bone, s32 dx, s32 dy, s32 dz) {
    gcall(FX_BLOOD, GV(u32, bone + 0x38) + (u32)dx, GV(u32, bone + 0x3C) + (u32)(HEAD_UP + dy), GV(u32, bone + 0x40) + (u32)dz, e);
}

/* A hit on the head (part) kills the zombie e; w: its work block. */
void port_head_burst(u32 e, u32 part, u32 w) {
    if (!g_exploding_heads || GV(s32, w + 0x1C) != 0) return;
    GV(s32, w + 0x1C) = (s32)(HEAD_BURST | (part & 0xFF));
    GV(s32, w + 0x20) = 0;
}

/* Every frame of such a zombie. 1: done here. */
int port_head_gone(u32 e, u32 w) {
    s32 v = GV(s32, w + 0x1C);
    if (v < HEAD_BURST) return 0;
    u32 part = (u32)v & 0xFF, bone = EN_BODY_OBJ(e, part);
    int i = 0;
    while (i < ngone && gone[i].bone != bone) i++;
    if (i == ngone && ngone < (int)(sizeof gone / sizeof *gone)) {
        gone[ngone].e = e; gone[ngone].w = w; gone[ngone].part = part; gone[ngone++].bone = bone;
    }
    s32 t = GV(s32, w + 0x20);
    if (t >= SPURT) return 1;
    GV(s32, w + 0x20) = t + 1;
    if (t == 0) {
        static const s16 at[6][3] = {{0, 0, 0}, {60, -40, 30}, {-60, -20, -30}, {30, -90, -50}, {-40, 40, 50}, {10, -140, 0}};
        for (int k = 0; k < 6; k++) blood(e, bone, at[k][0], at[k][1], at[k][2]);
        for (int k = 0; k < 3; k++) gcall(FX_CHUNKS, GV(u32, bone + 0x38), GV(u32, bone + 0x3C) + (u32)HEAD_UP, GV(u32, bone + 0x40), 0);
    } else if (t % 4 == 0) blood(e, bone, 0, 60, 0);  /* from the neck */
    return 1;
}

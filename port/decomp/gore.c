/* Exploding heads and arms shot off (the port's settings; off: the game as it
 * was sold, where nothing comes off).
 *
 * A zombie's head is two hit boxes on one bone: part 1 (kind 1), all of it,
 * and part 0 (kind 0), a spot on the forehead a tenth as high, which kills
 * at once whatever the gun. The head bursts when a shot at either kills.
 *
 * The game has the beginnings of both. For the head, a zombie's work block
 * has a "head shot off" (+0x1C) that nothing sets, and code each frame for
 * it (zombie.c, n_zombie_UpdateLostHead): set here to HEAD_BURST and the
 * body part, so a quick save keeps it. For the arms (kinds 3 and 4), all of
 * it but the pieces: n_zombie_LoseLimbs rolls for every hit on one (1 in 8
 * the forearm, else 1 in 16 the arm), shortens the hit box to the elbow or
 * takes it away, and each arm gone has the zombie take 35% more damage; but
 * the tables of pieces it looks in are blank on every release, so it never
 * goes through. Here a roll it wins does, with nothing in the tables; what's
 * gone is read back from the hit boxes.
 *
 * The model is one skin over its bones: a bone that's gone is made nothing
 * (its matrix 0) each time the matrices are worked out, which draws what's
 * on it in to a point at the joint, closed; and the game's own blood and
 * flying chunks come from there, for a moment. */
#include "enemprog.h"

int g_exploding_heads, g_arms_off;                   /* the settings */

#define HEAD_BURST   0x100                           /* + the part */
#define FX_BLOOD     0x800987F8u                     /* x, y, z, enemy (its colour) */
#define FX_CHUNKS    0x80099A60u                     /* x, y, z */
#define SPURT        18                              /* frames of blood after it */
#define HEAD_UP      (-90)                           /* the head's middle over its bone */
#define ELBOW        0x140                           /* a hit box's end (+0x396) with the forearm gone */

/* A part's place in the enemy's table (0x14-byte entries: shooting.c). */
int port_bank(u32 e);                 /* src/banks.c */
#define PART_DEF(e, p)  (GV(u32, 0x800BBB80u + (u32)(port_bank(e) * 4)) + (p) * 0x14)
#define DEF_KIND(d)     (GV(u16, (d) + 0x12) & 0x7FFF)

/* What of the part is gone: 0 nothing, 1 from the elbow, 2 all of it. */
static int part_gone(u32 e, u32 w, u32 part) {
    u32 kind = DEF_KIND(PART_DEF(e, part));
    if (kind <= 1) return GV(s32, w + 0x1C) == (s32)(HEAD_BURST | part) ? 2 : 0;
    if (kind != 3 && kind != 4) return 0;
    if (EN_BODY_KIND(e, part) < 0) return 2;
    return GV(s16, EN_BODY(e, part) + 0x396) == ELBOW && GV(s16, PART_DEF(e, part) + 0xE) > ELBOW;
}
/* The bone it starts at: the part's, or for a forearm the one on that. */
static u32 gone_bone(u32 e, u32 part, int how) {
    u32 b = EN_BODY_OBJ(e, part);
    if (how != 1) return b;
    for (u32 c = b + 0x50, i = 0; i < 16; i++, c += 0x50) if (GV(u32, c + 0x4C) == b) return c;
    return 0;
}

/* The bones made nothing: a zombie's program notes its own each frame. */
static struct { u32 e, w, part, bone; int how; } gone[96];
static int ngone;

void port_heads_hide(void) {                         /* before a chain of bones is multiplied out */
    for (int i = 0; i < ngone; i++) {
        /* (still that zombie, and gone: the rooms load over each other) */
        if (part_gone(gone[i].e, gone[i].w, gone[i].part) != gone[i].how || gone_bone(gone[i].e, gone[i].part, gone[i].how) != gone[i].bone) {
            gone[i--] = gone[--ngone];
            continue;
        }
        for (u32 k = 0; k < 5; k++) MEM_W32(gone[i].bone + 4 + k * 4, 0);   /* coord's 3x3 */
    }
}
static void note_gone(u32 e, u32 w, u32 part, int how) {
    u32 bone = gone_bone(e, part, how);
    int i = 0;
    while (i < ngone && gone[i].bone != bone) i++;
    if (!bone || i < ngone || ngone == (int)(sizeof gone / sizeof *gone)) return;
    gone[ngone].e = e; gone[ngone].w = w; gone[ngone].part = part; gone[ngone].how = how; gone[ngone++].bone = bone;
}

static void blood(u32 e, u32 bone, s32 dx, s32 dy, s32 dz) {
    gcall(FX_BLOOD, GV(u32, bone + 0x38) + (u32)dx, GV(u32, bone + 0x3C) + (u32)dy, GV(u32, bone + 0x40) + (u32)dz, e);
}
static void chunks(u32 bone, s32 dy) {
    gcall(FX_CHUNKS, GV(u32, bone + 0x38), GV(u32, bone + 0x3C) + (u32)dy, GV(u32, bone + 0x40), 0);
}

/* A hit on the head (part) kills the zombie e; w: its work block. */
void port_head_burst(u32 e, u32 part, u32 w) {
    if (!g_exploding_heads || GV(s32, w + 0x1C) != 0) return;
    GV(s32, w + 0x1C) = (s32)(HEAD_BURST | (part & 0xFF));
    GV(s32, w + 0x20) = 0;
}

/* The game's roll took off the part (whole), or its piece (the forearm):
 * 1 if it's to go. */
int port_arm_off(u32 e, u32 part, int whole) {
    if (!g_arms_off) return 0;
    if (!whole && GV(s16, EN_BODY(e, part) + 0x396) == ELBOW) return 0;   /* gone already */
    u32 bone = gone_bone(e, part, whole ? 2 : 1);
    if (!bone) return 0;
    for (int k = 0; k < 3; k++) blood(e, bone, k * 30 - 30, k * -30, 30 - k * 30);
    chunks(bone, 0);
    chunks(bone, 80);
    return 1;
}

/* Every frame of a zombie. */
void port_gone_update(u32 e, u32 w) {
    for (u32 p = 0; p < 24 && EN_BODY_END(e, p) >= 0; p++) {
        int how = part_gone(e, w, p);
        if (how) note_gone(e, w, p, how);
    }
    s32 v = GV(s32, w + 0x1C), t = GV(s32, w + 0x20);
    if (v < HEAD_BURST || t >= SPURT) return;
    u32 bone = EN_BODY_OBJ(e, v & 0xFF);
    GV(s32, w + 0x20) = t + 1;
    if (t == 0) {
        static const s16 at[6][3] = {{0, 0, 0}, {60, -40, 30}, {-60, -20, -30}, {30, -90, -50}, {-40, 40, 50}, {10, -140, 0}};
        for (int k = 0; k < 6; k++) blood(e, bone, at[k][0], HEAD_UP + at[k][1], at[k][2]);
        for (int k = 0; k < 3; k++) chunks(bone, HEAD_UP);
    } else if (t % 4 == 0) blood(e, bone, 0, HEAD_UP + 60, 0);   /* from the neck */
}

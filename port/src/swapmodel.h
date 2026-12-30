#ifndef SWAPMODEL_H
#define SWAPMODEL_H
#include "render.h"
#include "rt.h"
#define MESH_JOINTS 32
/* One character in one picture: which model, where its joints are, how it's lit. */
typedef struct MeshInst {
    int model, nj;
    uint32_t enemy, id0, view;               /* the enemy's record; its root's pose and view (gte.c) */
    DMat w[MESH_JOINTS], v;                   /* joints to the world, the world to the camera */
    double d[9], dt[3];                      /* a turn of the camera after that (Smooth camera) */
    double h, ws, cx, cy;                    /* the projection */
    float light[4][3];
} MeshInst;
typedef struct { float uv[2]; uint8_t j[4]; float w[4], p[4][3], n[4][3]; } SVtx;
typedef struct { int32_t src, par; float off[3]; int32_t stride; } MJointF;   /* the enemy's joint it turns with (-1: none), its own parent and place on it (-1: where the enemy's is); stride: a leg the enemy hasn't: 1, 2 thighs, 3, 4 shins */
#define LODS 4
typedef struct { int32_t src, par; float off[3]; int32_t stride, turn; } MJoint;       /* (as it is in the file, and one more: the last boss faces another way) */
typedef struct { double size; int ok, nlod, coat; uint32_t nv, nm, nf[LODS], nu[LODS]; MJoint mj[MESH_JOINTS]; SVtx *v; uint32_t *f[LODS], *used[LODS]; HdImg img; } Model;
#define MAX_CAST 3000
int cast_for(int type, uint32_t k, uint32_t e);            /* biocast.c: who plays a room's k-th enemy, or -1 */
const Model *cast_model(int i);
int cast_pose(uint32_t k, int cast, const Model *m, DMat *X);   /* biomoves.inc: in its own movements? */
void cast_look(void);                              /* looks for them (once) */
const char *cast_said(void);                      /* what came of it, to show once; or NULL */
typedef struct { float x, y, z, vx, vy, r, g, b; } MeshV;
/* An instance made ready to draw: its corners on the screen, its triangles far to near. */
typedef struct { const MeshInst *in; const uint32_t *f; uint32_t n; MeshV *v; uint32_t *ord; uint32_t cv, cn; double cx, cy; int cut; } MeshDraw;   /* cut: some of it reaches the near plane */
int swap_prim(const RPrim *p, int off_x, int off_y, RPrim *mesh);   /* 0: not a swapped enemy's; 1: not to be drawn; 2: draw *mesh instead */
void swap_new_picture(void);
MeshInst *mesh_new(void);                        /* (a place in a ring: good for the next few pictures) */
void mesh_ready(MeshDraw *d, const RPrim *p);
int mesh_tris(const MeshDraw *d, const RPrim *p, uint32_t i, RPrim out[2]);   /* the i-th triangle: 0, 1 or 2 (cut at the near plane) */
const HdImg *mesh_image(const RPrim *p);
#endif

/* Runtime-internal declarations (not used by generated code). */
#ifndef RT_H
#define RT_H

#include <stdarg.h>
#include <stdint.h>

#include "recomp.h"

/* The PS1 CPU runs at 33.8688 MHz. Each poll slice stands for a guess at
 * how long the game's code between polls took on the real machine. */
#define CPU_HZ        33868800
#define POLL_SLICE    64          /* backward branches per poll */
#define POLL_CYCLES   (POLL_SLICE * 24)

extern uint64_t g_cycles;
extern uint32_t g_frame;
extern uint32_t g_cop0_sr, g_cop0_cause, g_cop0_epc;

void rt_fatal(const char *fmt, ...) __attribute__((noreturn, format(printf, 1, 2)));
void rt_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void rt_dump_state(void);
int rt_hle_call(uint32_t addr);
int rt_irq_enabled(void);
void irq_check(void);
void rt_return_from_exception(void) __attribute__((noreturn));

/* Pointer into RAM for a game address (RAM only). */
extern int g_ram_ext_used;
static inline uint8_t *ram_ptr(uint32_t a) { return g_ram + (a & 0x7FFFFF); }
void ram_read(uint32_t a, void *dst, uint32_t n);
void ram_write(uint32_t a, const void *src, uint32_t n);
const char *ram_str(uint32_t a);

/* thread.c */
uint32_t thread_open(uint32_t pc, uint32_t sp, uint32_t gp);
int thread_close(uint32_t h);
int thread_change(uint32_t h);
void coro_init(void);
void coro_irq_run(void (*body)(void));
void coro_irq_return(void) __attribute__((noreturn));

/* mdec.c: the frame the last movie picture was decoded on */
extern uint32_t g_mdec_frame;

/* card.c */
void card_set_dir(const char *dir);
const char *card_last_file(int written);         /* "bu00:NAME", "" if none */
int card_file_digest(const char *full, uint32_t *out);
unsigned card_write_count(void);

/* bios.c */
void bios_call(uint32_t table, uint32_t fn);
void bios_exception(void);
void bios_init(void);
void bios_vblank(void);

/* hardware: interrupts (irq.c) */
enum { IRQ_VBLANK = 0, IRQ_GPU, IRQ_CDROM, IRQ_DMA, IRQ_TMR0, IRQ_TMR1, IRQ_TMR2, IRQ_SIO0, IRQ_SIO, IRQ_SPU };
extern uint32_t g_istat, g_imask;
void irq_raise(int n);
int irq_pending(void);

/* hardware clock: advances timers, vblank, CD, etc. */
void hw_advance(uint32_t cycles);
void hw_init(void);
uint32_t hw_read(uint32_t a, int size);
void hw_write(uint32_t a, uint32_t v, int size);

/* gpu.c */
void gpu_init(void);
void gpu_write_gp0(uint32_t v);
void gpu_write_gp1(uint32_t v);
uint32_t gpu_read(void);
uint32_t gpu_status(void);
void gpu_vblank(void);
extern uint32_t g_gp0_src;
extern int g_widescreen, g_subpixel;
/* o: the model the corner belongs to (its matrices' chain), 0 if not known */
int gte_precise(uint32_t addr, uint32_t word, float *x, float *y, float *z, uint32_t *o);   /* o: its part's pose (gte_pose), 0 not known */
/* A model part's pose when it was drawn (gte.c): the chain of coordinates
 * from the part to the model's root, each one's own matrix (to its
 * parent), and the part's place in the world. n 0: too long a chain. */
#define GTE_CHAIN 14
typedef struct { double r[9], t[3]; } DMat;     /* rotation in 1.0 = 4096 units, translation */
typedef struct { uint32_t id, coord, root; int n; uint32_t chain[GTE_CHAIN]; DMat local[GTE_CHAIN], w; uint32_t art; double zoom[2]; uint32_t view, frame; } GtePose;   /* art, zoom: g_pose_art, g_pose_zoom */
/* The view it was drawn from (gte_view): world to screen, and the
 * projection's distance. */
typedef struct { uint32_t id; DMat ws; double h; } GteView;
const GteView *gte_view(uint32_t id);           /* NULL: not known (any more) */
const GtePose *gte_pose(uint32_t id);           /* NULL: not known (any more) */
uint32_t gte_pose_last(void);                    /* the newest one's number */
/* A part whose coordinate is a local variable of the game's (the effects'
 * sprites): the name it goes by from one picture to the next (0: its
 * coordinate's address), and its size, for smooth movement. */
extern uint32_t g_pose_name;
extern double g_pose_size[2];
extern uint32_t g_pose_art;                     /* and its picture */
extern double g_pose_zoom[2];                   /* how much larger than its picture it's drawn: its growth, whichever the picture */
void gte_precise_frame(void);
/* A corner gte_precise gives with a depth under GTE_VIEW_Z / 2 wasn't
 * projected (it's nearer than GTE_NEAR_Z, or behind the camera): x and y
 * are its view position, the depth its own plus GTE_VIEW_Z (gte.c, rtp). */
#define GTE_NEAR_Z 16.0
#define GTE_VIEW_Z (-100000.0)
void gte_projection(double *h, double *ofx, double *ofy);
extern uint16_t g_vram[512][1024];
typedef struct {
    int x, y, w, h;          /* displayed VRAM area */
    int rgb24;
    int enabled;
} GpuDisplay;
void gpu_display(GpuDisplay *d);
void display_grab_rgb(uint8_t *rgb, int *w, int *h);
void display_grab_bgrx(uint32_t *out, int *w, int *h);   /* out: 2560x1920 */
void display_frame_update(void);
extern int g_opt_widescreen;

/* dma.c */
void dma_write(uint32_t a, uint32_t v);
uint32_t dma_read(uint32_t a);

/* cdrom.c */
int cd_open(const char *path);
void cd_init(void);
uint8_t cd_read_reg(int r);
void cd_write_reg(int r, uint8_t v);
void cd_advance(uint32_t cycles);
uint32_t cd_dma_read(void);
int cd_read_sector_raw(uint32_t lba, uint8_t out[2352]);

/* timers.c */
void timers_advance(uint32_t cycles);
uint32_t timers_read(uint32_t a);
void timers_write(uint32_t a, uint32_t v);
void timers_hblank(int n);

/* spu.c */
uint16_t spu_read(uint32_t a);
void spu_write(uint32_t a, uint16_t v);
void spu_dma_write(uint32_t v);
uint32_t spu_dma_read(void);
void spu_advance(uint32_t cycles);
void spu_xa_sector(const uint8_t *sector);
int spu_take_samples(int16_t *dst, int n);   /* stereo frames at 44.1 kHz */
int spu_samples_available(void);

/* sio.c (controllers, memory cards) */
uint32_t sio_read(uint32_t a, int size);
void sio_write(uint32_t a, uint32_t v, int size);
void sio_advance(uint32_t cycles);

/* mdec.c */
uint32_t mdec_read(uint32_t a);
void mdec_write(uint32_t a, uint32_t v);
void mdec_dma_in(uint32_t v);
uint32_t mdec_dma_out(void);
int mdec_out_ready(void);
void dma_mdec_kick(void);

/* input from the platform layer: PS1 pad and mouse state */
typedef struct {
    uint16_t buttons;        /* PS1 button bits, 1 = pressed */
    int mouse_present;
    int mouse_dx, mouse_dy;  /* accumulated since last poll */
    int mouse_left, mouse_right;
    int look_dx, look_dy;    /* the same motion, since the game's last player frame (FPS turning) */
    int gun;                 /* light gun: port 1 answers as a GunCon */
    int gun_x, gun_y;        /* where it points, in the game's 320x240 picture; -1: off screen */
    int gun_trigger, gun_a, gun_b;
    uint16_t gun_move;       /* light gun with movement (#26): PS1 direction bits, and Cross for sprint, to walk and turn by */
} InputState;
extern InputState g_input;
void input_guncon(uint8_t out[8]);   /* sio.c: a GunCon's answer (type, then buttons, X, Y) */
void input_take_look(int *dx, int *dy);
void plat_rumble(int motor, int level);   /* the PC's controller: motor 0 small (on/off), 1 large (level 0-255; 0 stops) */   /* sio.c: the motion for this game frame */

/* platform hooks (headless or SDL) */
int game_player_in_control(void);
int game_item_at_hand(void);                  /* an item to pick up within reach of the player */
void rt_set_look_limit(int degrees);
void plat_frame(void);      /* called once per vblank */
void plat_poll_look(void);  /* mouse motion that came in since, for FPS turning (input_take_look) */
int plat_quit(void);
void plat_fatal(const char *msg);   /* show the error before exiting */

#endif

/* The high-resolution picture on the graphics card (render_gpu.h), with
 * OpenGL 4.3 compute shaders: render_gpu.c's Direct3D 11 renderer for
 * Linux, the same buffers and passes (render_gl.glsl is render_gpu.hlsl in
 * GLSL). Its own OpenGL context, in a hidden window, beside SDL's renderer;
 * the picture comes back to the processor made at the window's size and
 * SDL shows it. Without OpenGL 4.3 or double precision in shaders,
 * rgpu_init fails and the processor draws. */
#include <SDL.h>
#include <SDL_opengl.h>

#include "render_gpu.h"
#include "render_bins.h"
#include "texpack.h"
#include "rt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the shader's source, built in */
__asm__(".section .rodata\n"
        ".globl rgl_glsl\n"
        "rgl_glsl:\n"
        ".incbin \"src/render_gl.glsl\"\n"
        ".byte 0\n"
        ".text\n");
extern const char rgl_glsl[];

#ifndef GL_COMPUTE_SHADER
#define GL_COMPUTE_SHADER 0x91B9
#endif
#ifndef GL_SHADER_STORAGE_BUFFER
#define GL_SHADER_STORAGE_BUFFER 0x90D2
#endif
#ifndef GL_SHADER_STORAGE_BARRIER_BIT
#define GL_SHADER_STORAGE_BARRIER_BIT 0x00002000
#endif
#ifndef GL_BUFFER_UPDATE_BARRIER_BIT
#define GL_BUFFER_UPDATE_BARRIER_BIT 0x00000200
#endif
#ifndef GL_UNIFORM_BUFFER
#define GL_UNIFORM_BUFFER 0x8A11
#endif
#ifndef GL_COPY_READ_BUFFER
#define GL_COPY_READ_BUFFER 0x8F36
#define GL_COPY_WRITE_BUFFER 0x8F37
#endif
#ifndef GL_TIMESTAMP
#define GL_TIMESTAMP 0x8E28
#endif
#ifndef GL_QUERY_RESULT_AVAILABLE
#define GL_QUERY_RESULT_AVAILABLE 0x8867
#define GL_QUERY_RESULT 0x8866
#endif
#ifndef GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS
#define GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS 0x90DD
#define GL_MAX_COMPUTE_SHADER_STORAGE_BLOCKS 0x90DB
#define GL_MAX_SHADER_STORAGE_BLOCK_SIZE 0x90DE
#endif

typedef char GLch;
#define GLF(ret, name, args) static ret (APIENTRY *name) args;
#define GL_FUNCS \
    GLF(GLuint, p_CreateShader, (GLenum)) \
    GLF(void, p_ShaderSource, (GLuint, GLsizei, const GLch *const *, const GLint *)) \
    GLF(void, p_CompileShader, (GLuint)) \
    GLF(void, p_GetShaderiv, (GLuint, GLenum, GLint *)) \
    GLF(void, p_GetShaderInfoLog, (GLuint, GLsizei, GLsizei *, GLch *)) \
    GLF(void, p_DeleteShader, (GLuint)) \
    GLF(GLuint, p_CreateProgram, (void)) \
    GLF(void, p_AttachShader, (GLuint, GLuint)) \
    GLF(void, p_LinkProgram, (GLuint)) \
    GLF(void, p_GetProgramiv, (GLuint, GLenum, GLint *)) \
    GLF(void, p_GetProgramInfoLog, (GLuint, GLsizei, GLsizei *, GLch *)) \
    GLF(void, p_UseProgram, (GLuint)) \
    GLF(void, p_GenBuffers, (GLsizei, GLuint *)) \
    GLF(void, p_DeleteBuffers, (GLsizei, const GLuint *)) \
    GLF(void, p_BindBuffer, (GLenum, GLuint)) \
    GLF(void, p_BufferData, (GLenum, GLsizeiptr, const void *, GLenum)) \
    GLF(void, p_BufferSubData, (GLenum, GLintptr, GLsizeiptr, const void *)) \
    GLF(void, p_GetBufferSubData, (GLenum, GLintptr, GLsizeiptr, void *)) \
    GLF(void, p_CopyBufferSubData, (GLenum, GLenum, GLintptr, GLintptr, GLsizeiptr)) \
    GLF(void, p_BindBufferBase, (GLenum, GLuint, GLuint)) \
    GLF(void, p_DispatchCompute, (GLuint, GLuint, GLuint)) \
    GLF(void, p_MemoryBarrier, (GLbitfield)) \
    GLF(void, p_GenQueries, (GLsizei, GLuint *)) \
    GLF(void, p_QueryCounter, (GLuint, GLenum)) \
    GLF(void, p_GetQueryObjectiv, (GLuint, GLenum, GLint *)) \
    GLF(void, p_GetQueryObjectui64v, (GLuint, GLenum, GLuint64 *)) \
    GLF(GLenum, p_GetError, (void)) \
    GLF(void, p_GetIntegerv, (GLenum, GLint *)) \
    GLF(const GLubyte *, p_GetString, (GLenum)) \
    GLF(void, p_Flush, (void)) \
    GLF(void, p_BindTexture, (GLenum, GLuint)) \
    GLF(void, p_TexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
    GLF(void, p_PixelStorei, (GLenum, GLint)) \
    GLF(GLsync, p_FenceSync, (GLenum, GLbitfield)) \
    GLF(void, p_WaitSync, (GLsync, GLbitfield, GLuint64)) \
    GLF(void, p_DeleteSync, (GLsync))
GL_FUNCS
#undef GLF

static SDL_Window *gwin, *sdl_win;
static SDL_GLContext gctx, sdl_ctx;               /* ours; SDL's renderer's, shared with ours */
static int broken;

/* every call works in this context (SDL's renderer has its own) */
static int cur(void) {
    if (!gctx) return 0;
    if (SDL_GL_GetCurrentContext() != gctx && SDL_GL_MakeCurrent(gwin, gctx) != 0) return 0;
    return 1;
}

typedef struct { GLuint id; size_t bytes; } Buf;
static Buf b_hl, b_bare, b_z, b_zid, b_tmp;
static Buf b_ops, b_vram, b_pool, b_tiles, b_bins, b_hd;
static Buf b_gamma, b_pic, b_pmask, b_pic2;
static GLuint ub_params, ub_pic, ub_scale;
static Buf *last_pic;                            /* the picture rgpu_picture left on the card */
static int last_pw, last_ph;
static GLuint p_draw, p_copy_out, p_copy_in, p_read_out, p_pic_color, p_holes_across, p_holes_down, p_cracks_across,
    p_cracks_down, p_pic_scale;
static int S, W, H;
static int vram_all = 1;

typedef struct {
    uint32_t S, W, H, true_color;
    float depth_tol, cross_tol, margin_depth, depth_rel;
    uint32_t far_page, depth_any, margin_any, ntiles;
    int32_t cp_sx, cp_sy, cp_dx, cp_dy;
    uint32_t cp_w, cp_h, cp_mset, cp_mchk;
    uint32_t rd_x, rd_y, rd_w, rd_h;
} Consts;
static Consts K;

static void buf_free(Buf *b) {
    if (b->id) p_DeleteBuffers(1, &b->id);
    b->id = 0;
    b->bytes = 0;
}

static int buf_make(Buf *b, size_t bytes, const void *init) {
    buf_free(b);
    if (!bytes) bytes = 4;
    for (int i = 0; i < 8 && p_GetError() != GL_NO_ERROR; i++) {}   /* (an older error isn't this one's) */
    p_GenBuffers(1, &b->id);
    p_BindBuffer(GL_SHADER_STORAGE_BUFFER, b->id);
    p_BufferData(GL_SHADER_STORAGE_BUFFER, (GLsizeiptr)bytes, init, GL_DYNAMIC_DRAW);
    if (p_GetError() != GL_NO_ERROR) { buf_free(b); return 0; }
    b->bytes = bytes;
    return 1;
}

static int buf_zero(Buf *b, size_t bytes) {
    void *z = calloc(1, bytes ? bytes : 4);
    int ok = z && buf_make(b, bytes, z);
    free(z);
    return ok;
}

/* at least this many bytes (grown by doubling); the contents may go */
static int buf_fit(Buf *b, size_t bytes) {
    if (b->id && b->bytes >= bytes) return 1;
    size_t m = b->bytes ? b->bytes : 4096;
    while (m < bytes) m *= 2;
    return buf_make(b, m, NULL);
}

static void buf_put(Buf *b, size_t at, const void *data, size_t bytes) {
    if (!bytes) return;
    p_BindBuffer(GL_SHADER_STORAGE_BUFFER, b->id);
    p_BufferSubData(GL_SHADER_STORAGE_BUFFER, (GLintptr)at, (GLsizeiptr)bytes, data);
}

static void bind(int slot, const Buf *b) { p_BindBufferBase(GL_SHADER_STORAGE_BUFFER, (GLuint)slot, b->id); }

static void consts_put(void) {
    p_BindBuffer(GL_UNIFORM_BUFFER, ub_params);
    p_BufferSubData(GL_UNIFORM_BUFFER, 0, sizeof K, &K);
    p_BindBufferBase(GL_UNIFORM_BUFFER, 0, ub_params);
}

static void run(GLuint prog, GLuint gx, GLuint gy) {
    p_UseProgram(prog);
    p_DispatchCompute(gx, gy, 1);
    p_MemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
}

/* ------------------------------------------------------------ HD images
 * As render_gpu.c: one arena on the card, an image sent once a round
 * (gpu_gen), grown on the card by doubling, up to hd_max words: 512 MiB,
 * or the driver's largest storage block if that's less. */
#ifndef GL_COPY_READ_BUFFER
#define GL_COPY_READ_BUFFER 0x8F36
#define GL_COPY_WRITE_BUFFER 0x8F37
#endif
static uint32_t hd_used, hd_cap, hd_max = 128u * 1024u * 1024u / 4u;
static uint32_t hd_gen = 1;
static unsigned hd_texgen;
static int hd_warned;

void rgpu_hd_reset(void) { hd_used = 0; if (++hd_gen == 0) hd_gen = 1; }

void rgpu_hd_keep(unsigned texgen) {
    if (texgen != hd_texgen || hd_used > hd_max / 4 * 3) { hd_texgen = texgen; rgpu_hd_reset(); }
}

int rgpu_hd_add(const HdImg *cim, uint32_t *offset) {
    HdImg *im = (HdImg *)cim;
    if (!gctx || !im || !im->px || im->w <= 0 || im->h <= 0 || !cur()) return 0;
    if (im->gpu_gen == hd_gen) { *offset = im->gpu_off; return 1; }
    size_t pixels = (size_t)im->w * (size_t)im->h;
    if (pixels > hd_max - hd_used) goto failed;
    uint32_t end = hd_used + (uint32_t)pixels;
    if (end > hd_cap || b_hd.bytes < (size_t)end * 4) {
        uint32_t cap = hd_cap ? hd_cap : 1u << 20;
        while (cap < end) cap = cap > hd_max / 2 ? hd_max : cap * 2;
        Buf next = {0};
        if (!buf_make(&next, (size_t)cap * 4, NULL)) {       /* the card is out of room: this is as big as it gets */
            hd_max = hd_cap > 0 ? hd_cap : hd_max;
            rt_log("gpu: no room for %u MiB of HD textures on the card: %u MiB it is", cap >> 18, hd_max >> 18);
            goto failed;
        }
        if (hd_used) {                                         /* the images so far, copied on the card */
            p_BindBuffer(GL_COPY_READ_BUFFER, b_hd.id);
            p_BindBuffer(GL_COPY_WRITE_BUFFER, next.id);
            p_CopyBufferSubData(GL_COPY_READ_BUFFER, GL_COPY_WRITE_BUFFER, 0, 0, (GLsizeiptr)hd_used * 4);
            p_BindBuffer(GL_COPY_READ_BUFFER, 0);
            p_BindBuffer(GL_COPY_WRITE_BUFFER, 0);
        }
        buf_free(&b_hd);
        b_hd = next;
        hd_cap = cap;
    }
    buf_put(&b_hd, (size_t)hd_used * 4, im->px, pixels * 4);
    *offset = hd_used;
    im->gpu_off = hd_used;
    im->gpu_gen = hd_gen;
    hd_used = end;
    return 1;
failed:
    if (!hd_warned) {
        rt_log("gpu: HD textures over %u MiB in one go: the rest show their original textures", hd_max >> 18);
        hd_warned = 1;
    }
    return 0;
}

/* ------------------------------------------------------------ setting up */
static GLuint compile(const char *entry) {
    char head[96];
    snprintf(head, sizeof head, "#version 430\n#define E_%s\n", entry);
    const char *src[2] = {head, rgl_glsl};
    GLuint sh = p_CreateShader(GL_COMPUTE_SHADER);
    p_ShaderSource(sh, 2, src, NULL);
    p_CompileShader(sh);
    GLint ok = 0;
    p_GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048] = "";
        p_GetShaderInfoLog(sh, sizeof log, NULL, log);
        rt_log("gpu: shader %s: %s", entry, log);
        p_DeleteShader(sh);
        return 0;
    }
    GLuint pr = p_CreateProgram();
    p_AttachShader(pr, sh);
    p_LinkProgram(pr);
    p_DeleteShader(sh);
    p_GetProgramiv(pr, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[2048] = "";
        p_GetProgramInfoLog(pr, sizeof log, NULL, log);
        rt_log("gpu: shader %s: %s", entry, log);
        return 0;
    }
    return pr;
}

static int make_picture(void) {
    size_t n = (size_t)W * H * 4;
    return buf_zero(&b_hl, n) && buf_zero(&b_bare, n) && buf_zero(&b_z, n) && buf_zero(&b_zid, n);
}

static int load_funcs(void) {
    struct { void **fn; const char *name; } t[] = {
        {(void **)&p_CreateShader, "glCreateShader"}, {(void **)&p_ShaderSource, "glShaderSource"},
        {(void **)&p_CompileShader, "glCompileShader"}, {(void **)&p_GetShaderiv, "glGetShaderiv"},
        {(void **)&p_GetShaderInfoLog, "glGetShaderInfoLog"}, {(void **)&p_DeleteShader, "glDeleteShader"},
        {(void **)&p_CreateProgram, "glCreateProgram"}, {(void **)&p_AttachShader, "glAttachShader"},
        {(void **)&p_LinkProgram, "glLinkProgram"}, {(void **)&p_GetProgramiv, "glGetProgramiv"},
        {(void **)&p_GetProgramInfoLog, "glGetProgramInfoLog"}, {(void **)&p_UseProgram, "glUseProgram"},
        {(void **)&p_GenBuffers, "glGenBuffers"}, {(void **)&p_DeleteBuffers, "glDeleteBuffers"},
        {(void **)&p_BindBuffer, "glBindBuffer"}, {(void **)&p_BufferData, "glBufferData"},
        {(void **)&p_BufferSubData, "glBufferSubData"}, {(void **)&p_GetBufferSubData, "glGetBufferSubData"},
        {(void **)&p_CopyBufferSubData, "glCopyBufferSubData"}, {(void **)&p_BindBufferBase, "glBindBufferBase"},
        {(void **)&p_DispatchCompute, "glDispatchCompute"}, {(void **)&p_MemoryBarrier, "glMemoryBarrier"},
        {(void **)&p_GenQueries, "glGenQueries"}, {(void **)&p_QueryCounter, "glQueryCounter"},
        {(void **)&p_GetQueryObjectiv, "glGetQueryObjectiv"}, {(void **)&p_GetQueryObjectui64v, "glGetQueryObjectui64v"},
        {(void **)&p_GetError, "glGetError"}, {(void **)&p_GetIntegerv, "glGetIntegerv"},
        {(void **)&p_GetString, "glGetString"}, {(void **)&p_Flush, "glFlush"},
        {(void **)&p_BindTexture, "glBindTexture"}, {(void **)&p_TexSubImage2D, "glTexSubImage2D"},
        {(void **)&p_PixelStorei, "glPixelStorei"}, {(void **)&p_FenceSync, "glFenceSync"},
        {(void **)&p_WaitSync, "glWaitSync"}, {(void **)&p_DeleteSync, "glDeleteSync"}};
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++)
        if (!(*t[i].fn = SDL_GL_GetProcAddress(t[i].name))) { rt_log("gpu: OpenGL has no %s", t[i].name); return 0; }
    return 1;
}

static void drop_context(void) {
    if (gctx) SDL_GL_DeleteContext(gctx);
    if (gwin) SDL_DestroyWindow(gwin);
    gctx = NULL;
    gwin = NULL;
}

static int init_device(int scale) {
    if (!SDL_WasInit(SDL_INIT_VIDEO) && SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) return 0;   /* (the headless runner's tests)*/
    SDL_GLContext prev = SDL_GL_GetCurrentContext();
    SDL_Window *prev_win = SDL_GL_GetCurrentWindow();
    SDL_GL_ResetAttributes();
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    gwin = SDL_CreateWindow("RESPeCt gpu", 0, 0, 16, 16, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    /* sharing with SDL's renderer (its context is the current one): the
     * picture goes into its texture on the card (rgpu_gl_show) */
    if (gwin && prev && !getenv("RT_GL_NOSHARE")) {
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 1);
        gctx = SDL_GL_CreateContext(gwin);
        if (gctx) { sdl_ctx = prev; sdl_win = prev_win; }
        else rt_log("gpu: no context shared with SDL's (%s): the picture goes through the processor", SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_SHARE_WITH_CURRENT_CONTEXT, 0);
    }
    if (gwin && !gctx) gctx = SDL_GL_CreateContext(gwin);
    SDL_GL_ResetAttributes();
    if (!gctx) {
        rt_log("gpu: no OpenGL 4.3 (%s)", SDL_GetError());
        drop_context();
        if (prev_win) SDL_GL_MakeCurrent(prev_win, prev);
        return 0;
    }
    int ok = cur() && load_funcs();
    const char *name = ok ? (const char *)p_GetString(GL_RENDERER) : "?";
    if (ok) {
        GLint bindings = 0, blocks = 0, size = 0;
        p_GetIntegerv(GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS, &bindings);
        p_GetIntegerv(GL_MAX_COMPUTE_SHADER_STORAGE_BLOCKS, &blocks);
        p_GetIntegerv(GL_MAX_SHADER_STORAGE_BLOCK_SIZE, &size);
        rt_log("gpu: OpenGL %s on %s (%d storage bindings, %d per shader, blocks up to %d MB)", p_GetString(GL_VERSION), name,
               bindings, blocks, size >> 20);
        if (bindings < 15 || blocks < 10) { rt_log("gpu: %s has too few storage buffers for the shaders", name); ok = 0; }
        uint64_t most = (uint64_t)(uint32_t)size, want = 512ull << 20;    /* the HD arena's limit */
        hd_max = (uint32_t)((most < want ? most : want) / 4);
    }
    if (ok) {
        p_draw = compile("draw");
        p_copy_out = compile("copy_out");
        p_copy_in = compile("copy_in");
        p_read_out = compile("read_out");
        p_pic_color = compile("pic_color");
        p_holes_across = compile("holes_across");
        p_holes_down = compile("holes_down");
        p_cracks_across = compile("cracks_across");
        p_cracks_down = compile("cracks_down");
        p_pic_scale = compile("pic_scale");
        ok = p_draw && p_copy_out && p_copy_in && p_read_out && p_pic_color && p_holes_across && p_holes_down &&
             p_cracks_across && p_cracks_down && p_pic_scale;
        if (!ok) rt_log("gpu: %s can't build the shaders (double precision?)", name);
    }
    if (ok) {
        GLuint u[3];
        p_GenBuffers(3, u);
        ub_params = u[0]; ub_pic = u[1]; ub_scale = u[2];
        p_BindBuffer(GL_UNIFORM_BUFFER, ub_params);
        p_BufferData(GL_UNIFORM_BUFFER, (sizeof K + 15) & ~(size_t)15, NULL, GL_DYNAMIC_DRAW);
        p_BindBuffer(GL_UNIFORM_BUFFER, ub_pic);
        p_BufferData(GL_UNIFORM_BUFFER, 32, NULL, GL_DYNAMIC_DRAW);
        p_BindBuffer(GL_UNIFORM_BUFFER, ub_scale);
        p_BufferData(GL_UNIFORM_BUFFER, 16, NULL, GL_DYNAMIC_DRAW);
        S = scale;
        W = 1024 * S;
        H = 512 * S;
        ok = buf_make(&b_gamma, 256 * 4, NULL) && buf_make(&b_vram, 1024 * 512 * 2, NULL) && buf_make(&b_hd, 4, NULL) &&
             buf_make(&b_tmp, 64, NULL) && make_picture();
        vram_all = 1;
        rgpu_hd_reset();
    }
    if (prev_win) SDL_GL_MakeCurrent(prev_win, prev);
    if (!ok) { drop_context(); return 0; }
    rt_log("gpu: drawing on %s, %dx", name, S);
    return 1;
}

int rgpu_init(int scale) {
    if (gctx) { rgpu_set_scale(scale); return 1; }
    if (broken || getenv("RT_NO_GL")) return 0;
    if (init_device(scale)) return 1;
    broken = 1;
    rt_log("gpu: the graphics card can't draw the game here; the processor draws it instead");
    return 0;
}

/* Smooth camera: a picture of its own, half VRAM's height (render_gpu.c). */
static Buf a_hl, a_bare, a_z, a_zid;
static int alt_on;

int rgpu_target(int alt) {
    if (!gctx || alt == alt_on) return 1;
    if (!cur()) return 0;
    if (alt && !a_hl.id) {
        size_t n = (size_t)W * (256 * S) * 4;
        if (!buf_zero(&a_hl, n) || !buf_zero(&a_bare, n) || !buf_zero(&a_z, n) || !buf_zero(&a_zid, n)) {
            buf_free(&a_hl); buf_free(&a_bare); buf_free(&a_z); buf_free(&a_zid);
            return 0;
        }
    }
    Buf t;
    t = b_hl; b_hl = a_hl; a_hl = t;
    t = b_bare; b_bare = a_bare; a_bare = t;
    t = b_z; b_z = a_z; a_z = t;
    t = b_zid; b_zid = a_zid; a_zid = t;
    H = alt ? 256 * S : 512 * S;
    alt_on = alt;
    return 1;
}

void rgpu_set_scale(int scale) {
    if (!gctx || (scale == S && b_hl.id) || !cur()) return;
    rgpu_target(0);
    buf_free(&a_hl); buf_free(&a_bare); buf_free(&a_z); buf_free(&a_zid);
    S = scale;
    W = 1024 * S;
    H = 512 * S;
    make_picture();
}

static void bind_picture(void) {
    bind(6, &b_hl); bind(7, &b_bare); bind(8, &b_z); bind(9, &b_zid); bind(10, &b_tmp);
}

/* ------------------------------------------------------------ timing
 * The card's time a frame (resurv.log): timestamps around its work, read a
 * few frames later, never waited for. */
#define TQ_FRAMES 4
#define TQ_PAIRS 48
static GLuint tq[TQ_FRAMES][TQ_PAIRS * 2];
static int tq_slot = -1, tq_n[TQ_FRAMES], tq_open[TQ_FRAMES], tq_ok = -1;
static double tq_sum_ms, tq_max_ms;
static double tq_last_ms = -1;
static unsigned tq_count;

static void tq_mark(int end) {
    if (tq_slot < 0 || !tq_open[tq_slot]) return;
    int k = tq_slot;
    if (tq_n[k] >= TQ_PAIRS * 2 || end != (tq_n[k] & 1)) return;
    p_QueryCounter(tq[k][tq_n[k]++], GL_TIMESTAMP);
}

void rgpu_frame_tick(void) {
    if (!gctx || !cur()) return;
    if (tq_ok < 0) {
        for (int f = 0; f < TQ_FRAMES; f++) p_GenQueries(TQ_PAIRS * 2, tq[f]);
        tq_ok = p_GetError() == GL_NO_ERROR;
    }
    if (!tq_ok) return;
    if (tq_slot >= 0 && tq_open[tq_slot] && (tq_n[tq_slot] & 1)) tq_mark(1);
    tq_slot = (tq_slot + 1) % TQ_FRAMES;
    int k = tq_slot;
    if (tq_open[k] && tq_n[k] >= 2) {
        GLint avail = 0;
        p_GetQueryObjectiv(tq[k][tq_n[k] - 1], GL_QUERY_RESULT_AVAILABLE, &avail);
        if (avail) {
            GLuint64 total = 0;
            for (int i = 0; i + 1 < tq_n[k]; i += 2) {
                GLuint64 a = 0, b = 0;
                p_GetQueryObjectui64v(tq[k][i], GL_QUERY_RESULT, &a);
                p_GetQueryObjectui64v(tq[k][i + 1], GL_QUERY_RESULT, &b);
                if (b > a) total += b - a;
            }
            double ms = (double)total / 1e6;
            tq_sum_ms += ms;
            tq_count++;
            tq_last_ms = ms;
            if (ms > tq_max_ms) tq_max_ms = ms;
        }
    }
    tq_n[k] = 0;
    tq_open[k] = 1;
}

double rgpu_last_ms(void) { double v = tq_last_ms; tq_last_ms = -1; return v; }
void rgpu_timing(double *card_avg, double *card_max, double *present_avg, double *present_max) {
    *card_avg = tq_count ? tq_sum_ms / tq_count : -1;
    *card_max = tq_count ? tq_max_ms : -1;
    *present_avg = *present_max = -1;
    tq_sum_ms = tq_max_ms = 0;
    tq_count = 0;
}

/* ------------------------------------------------------------ drawing */
static uint32_t *tile_n, *tile_at;
static int tile_cap;
static uint32_t *touched, *tlist, *binv;
static size_t touched_cap, binv_cap, tlist_cap;

static int op_rects(const uint32_t *o, int r[4][4]) {
    int kind = (int)o[GO_KIND];
    if (kind == GK_TRI || kind == GK_RECT) {
        int x0 = (int)o[GO_X0], x1 = (int)o[GO_X1], y0 = (int)o[GO_Y0], y1 = (int)o[GO_Y1];
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= W) x1 = W - 1;
        if (y1 >= H) y1 = H - 1;
        if (x0 > x1 || y0 > y1) return 0;
        r[0][0] = x0; r[0][1] = x1; r[0][2] = y0; r[0][3] = y1;
        return 1;
    }
    int xs[2][2], ys[2][2], nx = 1, ny = 1;
    int sx = (((int)o[GO_RX] * S) % W + W) % W, lx = (int)o[GO_RW] * S;
    int sy = (((int)o[GO_RY] * S) % H + H) % H, ly = (int)o[GO_RH] * S;
    if (lx <= 0 || ly <= 0) return 0;
    if (lx > W) lx = W;
    if (ly > H) ly = H;
    xs[0][0] = sx; xs[0][1] = sx + lx - 1;
    if (xs[0][1] >= W) { xs[1][0] = 0; xs[1][1] = xs[0][1] - W; xs[0][1] = W - 1; nx = 2; }
    ys[0][0] = sy; ys[0][1] = sy + ly - 1;
    if (ys[0][1] >= H) { ys[1][0] = 0; ys[1][1] = ys[0][1] - H; ys[0][1] = H - 1; ny = 2; }
    int n = 0;
    for (int j = 0; j < ny; j++)
        for (int i = 0; i < nx; i++) {
            r[n][0] = xs[i][0]; r[n][1] = xs[i][1]; r[n][2] = ys[j][0]; r[n][3] = ys[j][1];
            n++;
        }
    return n;
}

void rgpu_draw(const uint32_t *ops, int n, const uint16_t *pool, size_t npool, const uint16_t *vram, const GpuParams *gp) {
    if (!gctx || n <= 0 || !cur()) return;
    int TX = W / 16, TY = H / 16, nt = TX * TY;
    if (tile_cap < nt) {
        free(tile_n); free(tile_at);
        tile_n = calloc((size_t)nt, 4);
        tile_at = calloc((size_t)nt, 4);
        tile_cap = nt;
    }
    size_t nt_touched = 0, nbins = 0;
    for (int k = 0; k < n; k++) {
        int r[4][4], nr = op_rects(ops + (size_t)k * GOP_WORDS, r);
        BinEdges be;
        bin_edges(ops + (size_t)k * GOP_WORDS, &be);
        for (int q = 0; q < nr; q++)
            for (int ty = r[q][2] >> 4; ty <= r[q][3] >> 4; ty++) {
                int lo = r[q][0] >> 4, hi = r[q][1] >> 4;
                bin_span(&be, ty, &lo, &hi);
                for (int tx = lo; tx <= hi; tx++) {
                    uint32_t t = (uint32_t)(ty * TX + tx);
                    if (!tile_n[t]) {
                        if (nt_touched == touched_cap) {
                            touched_cap = touched_cap ? touched_cap * 2 : 4096;
                            touched = realloc(touched, touched_cap * 4);
                        }
                        touched[nt_touched++] = t;
                    }
                    tile_n[t]++;
                    nbins++;
                }
            }
    }
    if (!nt_touched) return;
    if (nbins > binv_cap) { binv_cap = nbins * 2; binv = realloc(binv, binv_cap * 4); }
    if (nt_touched > tlist_cap) { tlist_cap = nt_touched * 2; tlist = realloc(tlist, tlist_cap * 16); }
    uint32_t off = 0;
    for (size_t i = 0; i < nt_touched; i++) {
        uint32_t t = touched[i];
        tlist[i * 4] = t % (uint32_t)TX;
        tlist[i * 4 + 1] = t / (uint32_t)TX;
        tlist[i * 4 + 2] = off;
        tlist[i * 4 + 3] = tile_n[t];
        tile_at[t] = off;
        off += tile_n[t];
    }
    for (int k = 0; k < n; k++) {
        int r[4][4], nr = op_rects(ops + (size_t)k * GOP_WORDS, r);
        BinEdges be;
        bin_edges(ops + (size_t)k * GOP_WORDS, &be);
        for (int q = 0; q < nr; q++)
            for (int ty = r[q][2] >> 4; ty <= r[q][3] >> 4; ty++) {
                int lo = r[q][0] >> 4, hi = r[q][1] >> 4;
                bin_span(&be, ty, &lo, &hi);
                for (int tx = lo; tx <= hi; tx++) binv[tile_at[ty * TX + tx]++] = (uint32_t)k;
            }
    }
    for (size_t i = 0; i < nt_touched; i++) tile_n[touched[i]] = 0;

    buf_fit(&b_ops, (size_t)n * GOP_WORDS * 4);
    buf_put(&b_ops, 0, ops, (size_t)n * GOP_WORDS * 4);
    {   /* the PS1's VRAM: only the rows that changed since the last batch */
        static uint16_t *sent;
        if (!sent) { sent = malloc(1024 * 512 * 2); vram_all = 1; }
        int y0 = 512, y1 = 0;
        if (vram_all) { y0 = 0; y1 = 512; }
        else
            for (int y = 0; y < 512; y++)
                if (memcmp(sent + y * 1024, vram + y * 1024, 2048)) { if (y < y0) y0 = y; y1 = y + 1; }
        if (y1 > y0) {
            buf_put(&b_vram, (size_t)y0 * 2048, vram + y0 * 1024, (size_t)(y1 - y0) * 2048);
            memcpy(sent + y0 * 1024, vram + y0 * 1024, (size_t)(y1 - y0) * 2048);
        }
        vram_all = 0;
    }
    if (npool) {
        uint32_t *p32 = malloc(npool * 4);
        for (size_t i = 0; i < npool; i++) p32[i] = pool[i];
        buf_fit(&b_pool, npool * 4);
        buf_put(&b_pool, 0, p32, npool * 4);
        free(p32);
    } else
        buf_fit(&b_pool, 4);
    buf_fit(&b_tiles, nt_touched * 16);
    buf_put(&b_tiles, 0, tlist, nt_touched * 16);
    buf_fit(&b_bins, nbins * 4);
    buf_put(&b_bins, 0, binv, nbins * 4);

    K.S = (uint32_t)S; K.W = (uint32_t)W; K.H = (uint32_t)H;
    K.true_color = (uint32_t)gp->true_color;
    K.depth_tol = gp->depth_tol; K.cross_tol = gp->cross_tol; K.margin_depth = gp->margin_depth; K.depth_rel = gp->depth_rel;
    K.far_page = (uint32_t)gp->far_page; K.depth_any = (uint32_t)gp->depth_any; K.margin_any = (uint32_t)gp->margin_any;
    K.ntiles = (uint32_t)nt_touched;
    consts_put();
    bind(0, &b_ops); bind(1, &b_vram); bind(2, &b_pool); bind(3, &b_tiles); bind(4, &b_bins); bind(5, &b_hd);
    bind_picture();
    GLuint gx = nt_touched < 32768 ? (GLuint)nt_touched : 32768, gy = (GLuint)((nt_touched + 32767) / 32768);
    tq_mark(0);
    run(p_draw, gx, gy);
    tq_mark(1);
    p_Flush();                                   /* the card starts on it while the game goes on */
}

void rgpu_copy(int sx, int sy, int dx, int dy, int w, int h, int mask_set, int mask_check) {
    if (!gctx || w <= 0 || h <= 0 || !cur()) return;
    size_t n = (size_t)w * S * h * S * 4;
    if (b_tmp.bytes < n) buf_make(&b_tmp, n, NULL);
    K.S = (uint32_t)S; K.W = (uint32_t)W; K.H = (uint32_t)H;
    K.cp_sx = sx * S; K.cp_sy = sy * S; K.cp_dx = dx * S; K.cp_dy = dy * S;
    K.cp_w = (uint32_t)(w * S); K.cp_h = (uint32_t)(h * S);
    K.cp_mset = (uint32_t)mask_set; K.cp_mchk = (uint32_t)mask_check;
    consts_put();
    bind_picture();
    GLuint gx = (K.cp_w + 15) / 16, gy = (K.cp_h + 15) / 16;
    run(p_copy_out, gx, gy);
    run(p_copy_in, gx, gy);
}

void rgpu_read(int x0, int y0, int w, int h, uint16_t *hires, uint16_t *low, uint8_t *bare, float *z) {
    if (!gctx || w <= 0 || h <= 0 || !cur()) return;
    size_t n = (size_t)w * h * 3;
    if (b_tmp.bytes < n * 4) buf_make(&b_tmp, n * 4, NULL);
    K.S = (uint32_t)S; K.W = (uint32_t)W; K.H = (uint32_t)H;
    K.rd_x = (uint32_t)x0; K.rd_y = (uint32_t)y0; K.rd_w = (uint32_t)w; K.rd_h = (uint32_t)h;
    consts_put();
    bind_picture();
    run(p_read_out, ((GLuint)w + 15) / 16, ((GLuint)h + 15) / 16);
    uint32_t *src = malloc(n * 4);
    if (!src) return;
    p_BindBuffer(GL_SHADER_STORAGE_BUFFER, b_tmp.id);
    p_GetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, (GLsizeiptr)(n * 4), src);
    for (int y = 0; y < h; y++) {
        size_t row = (size_t)((y0 + y) % H) * W;
        for (int x = 0; x < w; x++) {
            size_t i = row + (size_t)((x0 + x) % W);
            const uint32_t *s = src + ((size_t)y * w + x) * 3;
            hires[i] = (uint16_t)s[0];
            low[i] = (uint16_t)(s[0] >> 16);
            bare[i] = (uint8_t)s[1];
            memcpy(&z[i], &s[2], 4);
        }
    }
    free(src);
}

void rgpu_picture(int x, int y, int w, int h, int gaps, const uint8_t gamma8[256], uint32_t *out, int ow, int oh, int smooth) {
    if (!gctx || w <= 0 || h <= 0 || !cur()) return;
    size_t n = (size_t)w * h;
    if (b_pic.bytes < n * 4 && (!buf_make(&b_pic, n * 4, NULL) || !buf_make(&b_pmask, n * 4, NULL))) return;
    int scaled = ow > 0 && oh > 0 && (ow != w || oh != h);
    if (scaled) {
        size_t n2 = (size_t)ow * oh;
        if (b_pic2.bytes < n2 * 4 && !buf_make(&b_pic2, n2 * 4, NULL)) return;
        n = n2;
    } else if (!b_pic2.id && !buf_make(&b_pic2, 64, NULL))
        return;
    static uint8_t last_gamma[256];
    static int gamma_set;
    if (!gamma_set || memcmp(last_gamma, gamma8, 256)) {
        uint32_t g[256];
        for (int i = 0; i < 256; i++) g[i] = gamma8[i];
        buf_put(&b_gamma, 0, g, sizeof g);
        memcpy(last_gamma, gamma8, 256);
        gamma_set = 1;
    }
    uint32_t pc[8] = {(uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, (uint32_t)S, (uint32_t)gaps, 0, 0};
    p_BindBuffer(GL_UNIFORM_BUFFER, ub_pic);
    p_BufferSubData(GL_UNIFORM_BUFFER, 0, sizeof pc, pc);
    p_BindBufferBase(GL_UNIFORM_BUFFER, 1, ub_pic);
    uint32_t sc[4] = {(uint32_t)ow, (uint32_t)oh, (uint32_t)smooth, 0};
    p_BindBuffer(GL_UNIFORM_BUFFER, ub_scale);
    p_BufferSubData(GL_UNIFORM_BUFFER, 0, sizeof sc, sc);
    p_BindBufferBase(GL_UNIFORM_BUFFER, 2, ub_scale);
    K.S = (uint32_t)S; K.W = (uint32_t)W; K.H = (uint32_t)H;
    consts_put();
    bind_picture();
    bind(11, &b_gamma); bind(12, &b_pic); bind(13, &b_pmask); bind(14, &b_pic2);
    tq_mark(0);
    run(p_pic_color, ((GLuint)w + 15) / 16, ((GLuint)h + 15) / 16);
    extern int display_holes(void);
    if (gaps && display_holes()) {
        run(p_holes_across, ((GLuint)h + 63) / 64, 1);
        run(p_holes_down, ((GLuint)w + 63) / 64, 1);
    }
    if (gaps) {
        run(p_cracks_across, ((GLuint)h + 63) / 64, 1);
        run(p_cracks_down, ((GLuint)w + 63) / 64, 1);
    }
    if (scaled) run(p_pic_scale, ((GLuint)ow + 15) / 16, ((GLuint)oh + 15) / 16);
    tq_mark(1);
    last_pic = scaled ? &b_pic2 : &b_pic;
    last_pw = scaled ? ow : w;
    last_ph = scaled ? oh : h;
    if (!out) { p_Flush(); return; }
    p_BindBuffer(GL_SHADER_STORAGE_BUFFER, scaled ? b_pic2.id : b_pic.id);
    p_GetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, (GLsizeiptr)(n * 4), out);
}

/* The picture is shown by SDL (main_sdl.c). With the contexts shared it
 * stays on the card: rgpu_gl_show copies it into SDL's texture there (no
 * trip through the processor, no waiting for the card); the processor's
 * copy otherwise. */
#ifndef GL_PIXEL_UNPACK_BUFFER
#define GL_PIXEL_UNPACK_BUFFER 0x88EC
#endif
#ifndef GL_PIXEL_BUFFER_BARRIER_BIT
#define GL_PIXEL_BUFFER_BARRIER_BIT 0x00000080
#endif
#ifndef GL_TEXTURE_RECTANGLE
#define GL_TEXTURE_RECTANGLE 0x84F5
#endif
#ifndef GL_SYNC_GPU_COMMANDS_COMPLETE
#define GL_SYNC_GPU_COMMANDS_COMPLETE 0x9117
#endif
#ifndef GL_TIMEOUT_IGNORED
#define GL_TIMEOUT_IGNORED 0xFFFFFFFFFFFFFFFFull
#endif
#ifndef GL_UNSIGNED_INT_8_8_8_8_REV
#define GL_UNSIGNED_INT_8_8_8_8_REV 0x8367
#endif
#ifndef GL_BGRA
#define GL_BGRA 0x80E1
#endif
#ifndef GL_UNPACK_ROW_LENGTH
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#endif

int rgpu_present_on(void *hwnd) { (void)hwnd; return sdl_ctx != NULL; }
int rgpu_present(const uint32_t *cpu, int pw, int ph, int dx, int dy, int dw, int dh, int smooth,
                 void (*overlay)(void *hdc, void *arg), void *arg) {
    (void)cpu; (void)pw; (void)ph; (void)dx; (void)dy; (void)dw; (void)dh; (void)smooth; (void)overlay; (void)arg;
    return 0;
}
int rgpu_present_active(void) { return gctx && sdl_ctx != NULL && !broken; }

/* The last picture (pw x ph) into SDL's texture (an SDL_Texture of that size,
 * ARGB8888). 0: it couldn't be (the caller has no picture: make one on the
 * processor). */
int rgpu_gl_show(SDL_Texture *t, int pw, int ph) {
    if (!rgpu_present_active() || !last_pic || pw != last_pw || ph != last_ph || !cur()) return 0;
    /* The copy runs in SDL's own context: a texture changed from another
     * context is only seen there once it is bound again, and SDL (above all
     * sdl2-compat, on SDL3) keeps its texture bound, so it went on showing
     * old pictures. The picture buffer is shared and bound afresh each time. */
    p_MemoryBarrier(GL_PIXEL_BUFFER_BARRIER_BIT);
    GLsync fence = p_FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    p_Flush();
    float tw = 0, th = 0;
    if (SDL_GL_BindTexture(t, &tw, &th) != 0) { cur(); p_DeleteSync(fence); return 0; }   /* (SDL's context now) */
    GLint id = 0, row = 0, unpack = 0;
    GLenum target = 0x0DE1; /* GL_TEXTURE_2D */
    p_GetIntegerv(0x8069 /* GL_TEXTURE_BINDING_2D */, &id);
    if (!id) { p_GetIntegerv(0x84F6 /* GL_TEXTURE_BINDING_RECTANGLE */, &id); target = GL_TEXTURE_RECTANGLE; }
    if (id) {
        p_WaitSync(fence, 0, GL_TIMEOUT_IGNORED);          /* on the card: the picture is done first */
        p_GetIntegerv(GL_UNPACK_ROW_LENGTH, &row);
        p_GetIntegerv(0x88EF /* GL_PIXEL_UNPACK_BUFFER_BINDING */, &unpack);
        p_BindBuffer(GL_PIXEL_UNPACK_BUFFER, last_pic->id);
        p_PixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        p_TexSubImage2D(target, 0, 0, 0, pw, ph, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, (const void *)0);
        p_PixelStorei(GL_UNPACK_ROW_LENGTH, row);
        p_BindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)unpack);
    }
    SDL_GL_UnbindTexture(t);
    p_DeleteSync(fence);
    if (!id) return 0;
    static int said;
    if (!said) { said = 1; rt_log("gpu: the picture goes to the screen straight from the card"); }
    return 1;
}

void rgpu_write(const uint16_t *hires, const uint16_t *low, const uint8_t *bare, const float *z, const uint32_t *zid) {
    if (!gctx || !cur()) return;
    size_t n = (size_t)W * H;
    uint32_t *t = malloc(n * 4);
    if (!t) return;
    for (size_t i = 0; i < n; i++) t[i] = hires[i] | ((uint32_t)low[i] << 16);
    buf_put(&b_hl, 0, t, n * 4);
    for (size_t i = 0; i < n; i++) t[i] = bare[i];
    buf_put(&b_bare, 0, t, n * 4);
    buf_put(&b_z, 0, z, n * 4);
    buf_put(&b_zid, 0, zid, n * 4);
    free(t);
}

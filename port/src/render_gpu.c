/* The high-resolution picture on the graphics card (render_gpu.h), with
 * Direct3D 11 compute shaders. d3d11.dll, dxgi.dll and d3dcompiler_47.dll
 * are loaded at run time (Windows has them); without them, or without a
 * card that does double precision (the edges are worked out exactly, as
 * render.c does in 64-bit integers), rgpu_init fails and the CPU draws. */
#ifdef _WIN32
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>

#include "render_gpu.h"
#include "audio_out.h"
#include "render_bins.h"
#include "capture.h"
#include "texpack.h"
#include "rt.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the shader's source (render_gpu.hlsl), built in */
__asm__(".section .rdata,\"dr\"\n"
        ".globl rgpu_hlsl\n"
        "rgpu_hlsl:\n"
        ".incbin \"src/render_gpu.hlsl\"\n"
        ".byte 0\n"
        ".text\n");
extern const char rgpu_hlsl[];

/* The same shaders compiled by Microsoft's compiler (render_gpu.dxbc, made
 * with RT_DUMP_SHADERS on Windows), built in too, for where the compiler
 * there is can't make them: Wine and Proton's (vkd3d-shader) can't make
 * double precision for Direct3D 11, which the drawing needs. Used only
 * while they're of this very source (its CRC is in the file).
 * The file: "RGPUDXBC", the source's CRC, a count; for each a name (a
 * byte for its length), a size (4 bytes), the code. Empty: none. */
__asm__(".section .rdata,\"dr\"\n"
        ".globl rgpu_dxbc\n"
        "rgpu_dxbc:\n"
        ".incbin \"src/render_gpu.dxbc\"\n"
        ".globl rgpu_dxbc_end\n"
        "rgpu_dxbc_end:\n"
        ".text\n");
extern const unsigned char rgpu_dxbc[], rgpu_dxbc_end[];
unsigned long mz_crc32(unsigned long crc, const unsigned char *ptr, size_t buf_len);   /* miniz */

static uint32_t rd32le(const unsigned char *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* entry's built-in code, if it's of this source */
static const unsigned char *dxbc_find(const char *entry, uint32_t *size) {
    size_t n = (size_t)(rgpu_dxbc_end - rgpu_dxbc);
    const unsigned char *p = rgpu_dxbc, *end = rgpu_dxbc_end;
    if (n < 16 || memcmp(p, "RGPUDXBC", 8)) return NULL;
    if (rd32le(p + 8) != (uint32_t)mz_crc32(0, (const unsigned char *)rgpu_hlsl, strlen(rgpu_hlsl))) return NULL;
    uint32_t count = rd32le(p + 12);
    p += 16;
    for (uint32_t i = 0; i < count && p < end; i++) {
        size_t len = *p++;
        if (p + len + 4 > end) return NULL;
        const unsigned char *name = p;
        p += len;
        uint32_t sz = rd32le(p);
        p += 4;
        if ((size_t)(end - p) < sz) return NULL;
        if (len == strlen(entry) && !memcmp(name, entry, len)) { *size = sz; return p; }
        p += sz;
    }
    return NULL;
}

/* RT_DUMP_SHADERS=file: what Windows' compiler made, into file (for
 * render_gpu.dxbc) */
static unsigned char *dump_buf;
static size_t dump_len, dump_cap;
static uint32_t dump_count;
static void dump_add(const char *entry, const void *code, size_t size) {
    size_t need = dump_len + 1 + strlen(entry) + 4 + size;
    if (need > dump_cap) { dump_cap = need * 2; dump_buf = realloc(dump_buf, dump_cap); }
    if (!dump_buf) return;
    dump_buf[dump_len++] = (unsigned char)strlen(entry);
    memcpy(dump_buf + dump_len, entry, strlen(entry));
    dump_len += strlen(entry);
    for (int i = 0; i < 4; i++) dump_buf[dump_len++] = (unsigned char)(size >> (8 * i));
    memcpy(dump_buf + dump_len, code, size);
    dump_len += size;
    dump_count++;
}
/* (a capture build with a stale render_gpu.dxbc: into the saves folder) */
static int dxbc_stale;
static void dump_write(void) {
    const char *path = getenv("RT_DUMP_SHADERS");
    char own[MAX_PATH + 32];
    if (!path && capture_on() && dxbc_stale) {
        GetModuleFileNameA(NULL, own, MAX_PATH);
        char *sl = strrchr(own, '\\');
        if (sl) strcpy(sl + 1, "saves\\render_gpu.dxbc");
        path = own;
    }
    if (!path || !*path || !dump_count) return;
    FILE *f = fopen(path, "wb");
    if (!f) { rt_log("gpu: couldn't write %s", path); return; }
    uint32_t crc = (uint32_t)mz_crc32(0, (const unsigned char *)rgpu_hlsl, strlen(rgpu_hlsl));
    unsigned char h[16] = "RGPUDXBC";
    for (int i = 0; i < 4; i++) { h[8 + i] = (unsigned char)(crc >> (8 * i)); h[12 + i] = (unsigned char)(dump_count >> (8 * i)); }
    fwrite(h, 1, 16, f);
    fwrite(dump_buf, 1, dump_len, f);
    fclose(f);
    rt_log("gpu: %u compiled shaders written to %s", dump_count, path);
}

typedef HRESULT(WINAPI *PFN_CreateDXGIFactory1)(REFIID, void **);
typedef HRESULT(WINAPI *PFN_D3DCompile)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *, LPCSTR, LPCSTR,
                                         UINT, UINT, ID3DBlob **, ID3DBlob **);

static ID3D11Device *dev;
static ID3D11DeviceContext *ctx;
static ID3D11ComputeShader *cs_draw, *cs_copy_out, *cs_copy_in, *cs_read_out;
static ID3D11ComputeShader *cs_pic_color, *cs_holes_across, *cs_holes_down, *cs_cracks_across, *cs_cracks_down, *cs_pic_scale;
static ID3D11Buffer *cb, *cb_pic, *cb_scale;

typedef struct {
    ID3D11Buffer *buf;
    ID3D11ShaderResourceView *srv;
    ID3D11UnorderedAccessView *uav;
    UINT n, stride;                              /* elements, bytes each */
} Buf;

static Buf b_hl, b_bare, b_z, b_zid, b_tmp;      /* the picture; scratch */
static Buf b_ops, b_vram, b_pool, b_tiles, b_bins, b_hd;
static int *vram_resend;                          /* set: send all of VRAM with the next batch (a new card buffer) */
static Buf b_gamma, b_pic, b_pmask, b_pic2;      /* the picture shown */
static ID3D11Buffer *staging, *pic_staging;
static PFN_D3DCompile d3d_compile;               /* kept for the present shaders */
static Buf *last_pic;                            /* the picture rgpu_picture left on the card */
static int last_pw, last_ph;
static UINT staging_n, pic_staging_n;
static int S, W, H;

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
    if (b->uav) ID3D11UnorderedAccessView_Release(b->uav);
    if (b->srv) ID3D11ShaderResourceView_Release(b->srv);
    if (b->buf) ID3D11Buffer_Release(b->buf);
    memset(b, 0, sizeof *b);
}

/* A structured buffer of n elements (stride bytes), shader readable, and
 * writable (uav) or not. */
static int buf_make(Buf *b, UINT n, UINT stride, int uav, const void *init) {
    buf_free(b);
    if (!n) n = 1;
    D3D11_BUFFER_DESC d = {0};
    d.ByteWidth = n * stride;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE | (uav ? D3D11_BIND_UNORDERED_ACCESS : 0);
    d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    d.StructureByteStride = stride;
    D3D11_SUBRESOURCE_DATA sd = {init, 0, 0};
    if (FAILED(ID3D11Device_CreateBuffer(dev, &d, init ? &sd : NULL, &b->buf))) return 0;
    D3D11_SHADER_RESOURCE_VIEW_DESC sv = {0};
    sv.Format = DXGI_FORMAT_UNKNOWN;
    sv.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
    sv.Buffer.FirstElement = 0;
    sv.Buffer.NumElements = n;
    if (FAILED(ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)b->buf, &sv, &b->srv))) return 0;
    if (uav) {
        D3D11_UNORDERED_ACCESS_VIEW_DESC uv = {0};
        uv.Format = DXGI_FORMAT_UNKNOWN;
        uv.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
        uv.Buffer.FirstElement = 0;
        uv.Buffer.NumElements = n;
        if (FAILED(ID3D11Device_CreateUnorderedAccessView(dev, (ID3D11Resource *)b->buf, &uv, &b->uav))) return 0;
    }
    b->n = n;
    b->stride = stride;
    return 1;
}

/* An input buffer holding at least n elements (grown by doubling). */
static int buf_fit(Buf *b, UINT n, UINT stride, int uav) {
    if (b->buf && b->n >= n) return 1;
    UINT m = b->n ? b->n : 1024;
    while (m < n) m *= 2;
    return buf_make(b, m, stride, uav, NULL);
}

static void buf_put(Buf *b, const void *data, UINT n) {
    if (!n) return;
    D3D11_BOX box = {0, 0, 0, n * b->stride, 1, 1};
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)b->buf, 0, &box, data, 0, 0);
}

/* HD texture pack images on the card: copied into one arena buffer once
 * and kept there across batches (an image remembers its place, gpu_off,
 * for the arena's round, gpu_gen), so a frame drawn in several batches
 * doesn't send the same images again for each. The arena starts again
 * when the pack frees an image (its pixels may be reused) or fills up.
 * Grown on the card by doubling, up to hd_max words: 512 MiB (D3D11's
 * most elements in a buffer view), or a quarter of the card's own memory
 * if that's less, but never under the 128 MiB every card allows. */
static UINT hd_used, hd_cap, hd_max = 128u * 1024u * 1024u / 4u;
static uint32_t hd_gen = 1;                       /* this arena round (never 0) */
static unsigned hd_texgen;
static int hd_warned;

void rgpu_hd_reset(void) { hd_used = 0; if (++hd_gen == 0) hd_gen = 1; }

/* After a batch: keep the arena unless the pack freed something or it's 3/4 full. */
void rgpu_hd_keep(unsigned texgen) {
    if (texgen != hd_texgen || hd_used > hd_max / 4 * 3) { hd_texgen = texgen; rgpu_hd_reset(); }
}

int rgpu_hd_add(const HdImg *cim, uint32_t *offset) {
    HdImg *im = (HdImg *)cim;
    if (!dev || !im || !im->px || im->w <= 0 || im->h <= 0) return 0;
    if (im->gpu_gen == hd_gen) { *offset = im->gpu_off; return 1; }
    size_t pixels = (size_t)im->w * (size_t)im->h;
    if (pixels > hd_max - hd_used) goto failed;
    UINT end = hd_used + (UINT)pixels;
    if (end > hd_cap || b_hd.n < end) {
        /* Allocate transactionally: existing descriptors must remain valid
         * if this image cannot be transferred. */
        UINT cap = hd_cap ? hd_cap : 1u << 20;
        while (cap < end) cap = cap > hd_max / 2 ? hd_max : cap * 2;
        Buf next = {0};
        if (!buf_make(&next, cap, 4, 0, NULL)) {
            buf_free(&next);
            hd_max = hd_cap > 0 ? hd_cap : hd_max;
            rt_log("gpu: no room for %u MiB of HD textures on the card: %u MiB it is", cap >> 18, hd_max >> 18);
            goto failed;
        }
        if (hd_used) {                                /* the images so far, copied on the card */
            D3D11_BOX box = {0, 0, 0, hd_used * 4, 1, 1};
            ID3D11DeviceContext_CopySubresourceRegion(ctx, (ID3D11Resource *)next.buf, 0, 0, 0, 0,
                                                      (ID3D11Resource *)b_hd.buf, 0, &box);
        }
        buf_free(&b_hd); b_hd = next;
        hd_cap = cap;
    }
    D3D11_BOX box = {hd_used * 4, 0, 0, end * 4, 1, 1};
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)b_hd.buf, 0, &box, im->px, 0, 0);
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

static void consts_put(void) {
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)cb, 0, NULL, &K, 0, 0);
}

static ID3D11ComputeShader *compile(PFN_D3DCompile comp, const char *entry) {
    ID3D11ComputeShader *cs = NULL;
    uint32_t size;
    const unsigned char *built = getenv("RT_DUMP_SHADERS") ? NULL : dxbc_find(entry, &size);
    if (built) {                                 /* compiled already (Microsoft's): what Wine can't make */
        if (SUCCEEDED(ID3D11Device_CreateComputeShader(dev, built, size, NULL, &cs)) && cs) return cs;
        rt_log("gpu: shader %s: the built-in copy wasn't taken; compiling it", entry);
    }
    ID3DBlob *code = NULL, *err = NULL;
    HRESULT hr = comp(rgpu_hlsl, strlen(rgpu_hlsl), "render_gpu.hlsl", NULL, NULL, entry, "cs_5_0",
                      D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err);
    if (FAILED(hr)) {
        rt_log("gpu: shader %s: %s", entry, err ? (const char *)ID3D10Blob_GetBufferPointer(err) : "failed");
        if (err) ID3D10Blob_Release(err);
        return NULL;
    }
    if (err) ID3D10Blob_Release(err);
    if (!built) dxbc_stale = 1;
    if (getenv("RT_DUMP_SHADERS") || capture_on()) dump_add(entry, ID3D10Blob_GetBufferPointer(code), ID3D10Blob_GetBufferSize(code));
    ID3D11Device_CreateComputeShader(dev, ID3D10Blob_GetBufferPointer(code), ID3D10Blob_GetBufferSize(code), NULL, &cs);
    ID3D10Blob_Release(code);
    return cs;
}

static int make_picture(void) {
    UINT n = (UINT)W * H;
    uint32_t *zero = calloc(n, 4);
    if (!zero) return 0;
    int ok = buf_make(&b_hl, n, 4, 1, zero) && buf_make(&b_bare, n, 4, 1, zero) && buf_make(&b_z, n, 4, 1, zero) &&
             buf_make(&b_zid, n, 4, 1, zero);
    free(zero);
    return ok;
}

static int init_device(int scale);
static int broken;                               /* the card couldn't be made to draw: not tried again */

int rgpu_init(int scale) {
    if (dev) {                                   /* switched back on: the device is still there */
        rgpu_set_scale(scale);
        return 1;
    }
    if (broken) return 0;
    if (init_device(scale)) return 1;
    if (dev) {                                   /* made, but it can't draw: let it go, the processor draws */
        broken = 1;
        if (ctx) ID3D11DeviceContext_Release(ctx);
        ID3D11Device_Release(dev);
        ctx = NULL;
        dev = NULL;
        rt_log("gpu: the graphics card can't draw the game here; the processor draws it instead");
    }
    return 0;
}

static int init_device(int scale) {
    HMODULE md3d = LoadLibraryA("d3d11.dll"), mdxgi = LoadLibraryA("dxgi.dll"), mcomp = LoadLibraryA("d3dcompiler_47.dll");
    if (!md3d || !mdxgi || !mcomp) { rt_log("gpu: Direct3D 11 not found"); return 0; }
    PFN_D3D11_CREATE_DEVICE create = (PFN_D3D11_CREATE_DEVICE)(void *)GetProcAddress(md3d, "D3D11CreateDevice");
    PFN_CreateDXGIFactory1 factory = (PFN_CreateDXGIFactory1)(void *)GetProcAddress(mdxgi, "CreateDXGIFactory1");
    PFN_D3DCompile comp = (PFN_D3DCompile)(void *)GetProcAddress(mcomp, "D3DCompile");
    if (!create || !factory || !comp) return 0;
    d3d_compile = comp;
    /* the card with the most memory of its own (not a processor's graphics) */
    IDXGIFactory1 *f = NULL;
    IDXGIAdapter1 *best = NULL;
    SIZE_T best_mem = 0;
    char name[128] = "?";
    if (SUCCEEDED(factory(&IID_IDXGIFactory1, (void **)&f))) {
        IDXGIAdapter1 *a;
        for (UINT i = 0; IDXGIFactory1_EnumAdapters1(f, i, &a) != DXGI_ERROR_NOT_FOUND; i++) {
            DXGI_ADAPTER_DESC1 d;
            IDXGIAdapter1_GetDesc1(a, &d);
            if (!(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && d.DedicatedVideoMemory > best_mem) {
                if (best) IDXGIAdapter1_Release(best);
                best = a;
                best_mem = d.DedicatedVideoMemory;
                WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, name, sizeof name, NULL, NULL);
            } else
                IDXGIAdapter1_Release(a);
        }
        IDXGIFactory1_Release(f);
    }
    D3D_FEATURE_LEVEL want = D3D_FEATURE_LEVEL_11_0, got;
    HRESULT hr = create((IDXGIAdapter *)best, best ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE, NULL, 0, &want, 1,
                        D3D11_SDK_VERSION, &dev, &got, &ctx);
    LARGE_INTEGER drv = {0};
    if (best) IDXGIAdapter1_CheckInterfaceSupport(best, &IID_IDXGIDevice, &drv);
    if (best) IDXGIAdapter1_Release(best);
    if (FAILED(hr)) { rt_log("gpu: no Direct3D 11 device (%08lX)", (unsigned long)hr); return 0; }
    D3D11_FEATURE_DATA_DOUBLES dbl = {0};
    D3D11_FEATURE_DATA_D3D11_OPTIONS opt = {0};
    ID3D11Device_CheckFeatureSupport(dev, D3D11_FEATURE_DOUBLES, &dbl, sizeof dbl);
    ID3D11Device_CheckFeatureSupport(dev, D3D11_FEATURE_D3D11_OPTIONS, &opt, sizeof opt);
    if (!dbl.DoublePrecisionFloatShaderOps || !opt.ExtendedDoublesShaderInstructions) {
        rt_log("gpu: %s has no double precision in shaders", name);
        ID3D11DeviceContext_Release(ctx);
        ID3D11Device_Release(dev);
        dev = NULL;
        return 0;
    }
    cs_draw = compile(comp, "draw");
    cs_copy_out = compile(comp, "copy_out");
    cs_copy_in = compile(comp, "copy_in");
    cs_read_out = compile(comp, "read_out");
    cs_pic_color = compile(comp, "pic_color");
    cs_holes_across = compile(comp, "holes_across");
    cs_holes_down = compile(comp, "holes_down");
    cs_cracks_across = compile(comp, "cracks_across");
    cs_cracks_down = compile(comp, "cracks_down");
    cs_pic_scale = compile(comp, "pic_scale");
    dump_write();
    if (!cs_draw || !cs_copy_out || !cs_copy_in || !cs_read_out || !cs_pic_color || !cs_holes_across || !cs_holes_down ||
        !cs_cracks_across || !cs_cracks_down || !cs_pic_scale)
        return 0;
    D3D11_BUFFER_DESC cd = {0};
    cd.ByteWidth = (sizeof K + 15) & ~15u;
    cd.Usage = D3D11_USAGE_DEFAULT;
    cd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(ID3D11Device_CreateBuffer(dev, &cd, NULL, &cb))) return 0;
    cd.ByteWidth = 32;
    if (FAILED(ID3D11Device_CreateBuffer(dev, &cd, NULL, &cb_pic))) return 0;
    cd.ByteWidth = 16;
    if (FAILED(ID3D11Device_CreateBuffer(dev, &cd, NULL, &cb_scale))) return 0;
    if (!buf_make(&b_gamma, 256, 4, 0, NULL)) return 0;
    if (!buf_make(&b_vram, 1024 * 512 / 2, 4, 0, NULL)) return 0;
    if (vram_resend) *vram_resend = 1;
    rgpu_hd_reset();
    if (!buf_make(&b_hd, 1, 4, 0, NULL)) return 0;
    S = scale;
    W = 1024 * S;
    H = 512 * S;
    if (!make_picture()) return 0;
    {   /* the HD arena's limit */
        unsigned long long q = (unsigned long long)best_mem / 4, most = 512ull << 20, least = 128ull << 20;
        hd_max = (UINT)((q > most ? most : q < least ? least : q) / 4);
    }
    rt_log("gpu: drawing on %s (%u MB), driver %u.%u.%u.%u, %dx", name, (unsigned)(best_mem >> 20), HIWORD(drv.HighPart), LOWORD(drv.HighPart),
           HIWORD(drv.LowPart), LOWORD(drv.LowPart), S);
    return 1;
}

/* Smooth camera (smooth.c): pictures drawn again go into a picture of
 * their own, half of VRAM's height (the shown buffer moved to its top),
 * so the game's own stays as it is. */
static Buf a_hl, a_bare, a_z, a_zid;
static int alt_on;

int rgpu_target(int alt) {
    if (!dev || alt == alt_on) return 1;
    if (alt && !a_hl.buf) {
        UINT n = (UINT)W * (UINT)(256 * S);
        uint32_t *zero = calloc(n, 4);
        int ok = zero && buf_make(&a_hl, n, 4, 1, zero) && buf_make(&a_bare, n, 4, 1, zero) && buf_make(&a_z, n, 4, 1, zero) &&
                 buf_make(&a_zid, n, 4, 1, zero);
        free(zero);
        if (!ok) { buf_free(&a_hl); buf_free(&a_bare); buf_free(&a_z); buf_free(&a_zid); return 0; }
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
    if (!dev || (scale == S && b_hl.buf)) return;
    rgpu_target(0);
    buf_free(&a_hl); buf_free(&a_bare); buf_free(&a_z); buf_free(&a_zid);
    S = scale;
    W = 1024 * S;
    H = 512 * S;
    buf_free(&b_tmp);
    make_picture();
}

static void bind_picture(void) {
    ID3D11UnorderedAccessView *u[5] = {b_hl.uav, b_bare.uav, b_z.uav, b_zid.uav, b_tmp.uav};
    ID3D11DeviceContext_CSSetUnorderedAccessViews(ctx, 0, 5, u, NULL);
    ID3D11DeviceContext_CSSetConstantBuffers(ctx, 0, 1, &cb);
}

/* ------------------------------------------------------------ binning */

static uint32_t *tile_n, *tile_at;              /* per tile: ops binned, next free slot */
static int tile_cap;
static uint32_t *touched, *tlist, *binv;
static size_t touched_cap, binv_cap;

/* The high-res rectangles an op covers (fills and uploads wrap round VRAM). */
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

/* How long the card spends on each frame (for resurv.log): timestamps
 * around its work, read back a few frames later (never waited for). */
#define TQ_FRAMES 4
#define TQ_PAIRS 48
static ID3D11Query *tq_disjoint[TQ_FRAMES], *tq_ts[TQ_FRAMES][TQ_PAIRS * 2];
static int tq_slot = -1, tq_n[TQ_FRAMES], tq_open[TQ_FRAMES], tq_ok = -1;
static double tq_sum_ms, tq_max_ms;
static unsigned tq_count;
static double tq_last_ms = -1;
double rgpu_last_ms(void) { double v = tq_last_ms; tq_last_ms = -1; return v; }
static double present_sum_ms, present_max_ms;
static unsigned present_count;

static void tq_mark(int end) {                   /* around a piece of the card's work (0 before, 1 after) */
    if (tq_slot < 0 || !tq_open[tq_slot]) return;
    int k = tq_slot;
    if (tq_n[k] >= TQ_PAIRS * 2 || (end != (tq_n[k] & 1))) return;
    ID3D11DeviceContext_End(ctx, (ID3D11Asynchronous *)tq_ts[k][tq_n[k]++]);
}

/* Once a frame (main_win32.c): close this frame's timing, read an old one. */
void rgpu_frame_tick(void) {
    if (!dev || !ctx) return;
    if (tq_ok < 0) {
        tq_ok = 1;
        D3D11_QUERY_DESC dd = {D3D11_QUERY_TIMESTAMP_DISJOINT, 0}, td = {D3D11_QUERY_TIMESTAMP, 0};
        for (int f = 0; f < TQ_FRAMES && tq_ok; f++) {
            if (FAILED(ID3D11Device_CreateQuery(dev, &dd, &tq_disjoint[f]))) tq_ok = 0;
            for (int i = 0; i < TQ_PAIRS * 2 && tq_ok; i++)
                if (FAILED(ID3D11Device_CreateQuery(dev, &td, &tq_ts[f][i]))) tq_ok = 0;
        }
        if (!tq_ok) rt_log("gpu: no timing of the card's work (no timestamp queries)");
    }
    if (!tq_ok) return;
    if (tq_slot >= 0 && tq_open[tq_slot]) {
        if (tq_n[tq_slot] & 1) tq_mark(1);
        ID3D11DeviceContext_End(ctx, (ID3D11Asynchronous *)tq_disjoint[tq_slot]);
    }
    tq_slot = (tq_slot + 1) % TQ_FRAMES;
    int k = tq_slot;
    if (tq_open[k]) {                            /* this slot's frame, TQ_FRAMES ago */
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj;
        if (ID3D11DeviceContext_GetData(ctx, (ID3D11Asynchronous *)tq_disjoint[k], &dj, sizeof dj, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK &&
            !dj.Disjoint && dj.Frequency) {
            UINT64 total = 0;
            int ok = 1;
            for (int i = 0; i + 1 < tq_n[k] && ok; i += 2) {
                UINT64 a, b;
                ok = ID3D11DeviceContext_GetData(ctx, (ID3D11Asynchronous *)tq_ts[k][i], &a, sizeof a, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK &&
                     ID3D11DeviceContext_GetData(ctx, (ID3D11Asynchronous *)tq_ts[k][i + 1], &b, sizeof b, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK;
                if (ok && b > a) total += b - a;
            }
            if (ok) {
                double ms = (double)total * 1000.0 / (double)dj.Frequency;
                tq_last_ms = ms;
                tq_sum_ms += ms;
                tq_count++;
                if (ms > tq_max_ms) tq_max_ms = ms;
            }
        }
    }
    tq_n[k] = 0;
    ID3D11DeviceContext_Begin(ctx, (ID3D11Asynchronous *)tq_disjoint[k]);
    tq_open[k] = 1;
}

/* The card's time a frame and the time spent handing pictures to Windows
 * (Present), since the last call: average and slowest (ms; -1: not known). */
void rgpu_timing(double *card_avg, double *card_max, double *present_avg, double *present_max) {
    *card_avg = tq_count ? tq_sum_ms / tq_count : -1;
    *card_max = tq_count ? tq_max_ms : -1;
    *present_avg = present_count ? present_sum_ms / present_count : -1;
    *present_max = present_count ? present_max_ms : -1;
    tq_sum_ms = tq_max_ms = 0;
    tq_count = 0;
    present_sum_ms = present_max_ms = 0;
    present_count = 0;
}

void rgpu_draw(const uint32_t *ops, int n, const uint16_t *pool, size_t npool, const uint16_t *vram, const GpuParams *gp) {
    if (!dev || n <= 0) return;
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
    tlist = realloc(tlist, nt_touched * 16);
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
    for (int k = 0; k < n; k++) {                /* in the queue's order: each tile's list is too */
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

    buf_fit(&b_ops, (UINT)n * GOP_WORDS, 4, 0);
    buf_put(&b_ops, ops, (UINT)n * GOP_WORDS);
    {   /* the PS1's VRAM: only the rows that changed since the last batch */
        static uint16_t *sent;
        static int all = 1;
        if (!sent) { sent = malloc(1024 * 512 * 2); all = 1; }
        int y0 = 512, y1 = 0;
        if (all || !sent) { y0 = 0; y1 = 512; }
        else
            for (int y = 0; y < 512; y++)
                if (memcmp(sent + y * 1024, vram + y * 1024, 2048)) { if (y < y0) y0 = y; y1 = y + 1; }
        if (y1 > y0) {
            D3D11_BOX box = {(UINT)y0 * 2048, 0, 0, (UINT)y1 * 2048, 1, 1};
            ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)b_vram.buf, 0, &box, vram + y0 * 1024, 0, 0);
            if (sent) memcpy(sent + y0 * 1024, vram + y0 * 1024, (size_t)(y1 - y0) * 2048);
        }
        all = 0;
        vram_resend = &all;
    }
    if (npool) {
        uint32_t *p32 = malloc(npool * 4);
        for (size_t i = 0; i < npool; i++) p32[i] = pool[i];
        buf_fit(&b_pool, (UINT)npool, 4, 0);
        buf_put(&b_pool, p32, (UINT)npool);
        free(p32);
    } else
        buf_fit(&b_pool, 1, 4, 0);
    buf_fit(&b_tiles, (UINT)nt_touched, 16, 0);
    buf_put(&b_tiles, tlist, (UINT)nt_touched);
    buf_fit(&b_bins, (UINT)nbins, 4, 0);
    buf_put(&b_bins, binv, (UINT)nbins);
    if (!b_tmp.buf) buf_make(&b_tmp, 16, 4, 1, NULL);

    K.S = (uint32_t)S; K.W = (uint32_t)W; K.H = (uint32_t)H;
    K.true_color = (uint32_t)gp->true_color;
    K.depth_tol = gp->depth_tol; K.cross_tol = gp->cross_tol; K.margin_depth = gp->margin_depth; K.depth_rel = gp->depth_rel;
    K.far_page = (uint32_t)gp->far_page; K.depth_any = (uint32_t)gp->depth_any; K.margin_any = (uint32_t)gp->margin_any;
    K.ntiles = (uint32_t)nt_touched;
    consts_put();
    ID3D11ShaderResourceView *srv[6] = {b_ops.srv, b_vram.srv, b_pool.srv, b_tiles.srv, b_bins.srv, b_hd.srv};
    ID3D11DeviceContext_CSSetShaderResources(ctx, 0, 6, srv);
    bind_picture();
    ID3D11DeviceContext_CSSetShader(ctx, cs_draw, NULL, 0);
    UINT gx = nt_touched < 32768 ? (UINT)nt_touched : 32768, gy = (UINT)((nt_touched + 32767) / 32768);
    tq_mark(0);
    ID3D11DeviceContext_Dispatch(ctx, gx, gy, 1);
    tq_mark(1);
}

void rgpu_copy(int sx, int sy, int dx, int dy, int w, int h, int mask_set, int mask_check) {
    if (!dev || w <= 0 || h <= 0) return;
    UINT n = (UINT)w * S * h * S;
    if (b_tmp.n < n) buf_make(&b_tmp, n, 4, 1, NULL);
    K.S = (uint32_t)S; K.W = (uint32_t)W; K.H = (uint32_t)H;
    K.cp_sx = sx * S; K.cp_sy = sy * S; K.cp_dx = dx * S; K.cp_dy = dy * S;
    K.cp_w = (uint32_t)(w * S); K.cp_h = (uint32_t)(h * S);
    K.cp_mset = (uint32_t)mask_set; K.cp_mchk = (uint32_t)mask_check;
    consts_put();
    bind_picture();
    UINT gx = (K.cp_w + 15) / 16, gy = (K.cp_h + 15) / 16;
    ID3D11DeviceContext_CSSetShader(ctx, cs_copy_out, NULL, 0);
    ID3D11DeviceContext_Dispatch(ctx, gx, gy, 1);
    ID3D11DeviceContext_CSSetShader(ctx, cs_copy_in, NULL, 0);
    ID3D11DeviceContext_Dispatch(ctx, gx, gy, 1);
}

void rgpu_read(int x0, int y0, int w, int h, uint16_t *hires, uint16_t *low, uint8_t *bare, float *z) {
    if (!dev || w <= 0 || h <= 0) return;
    UINT n = (UINT)w * h * 3;
    if (b_tmp.n < n) buf_make(&b_tmp, n, 4, 1, NULL);
    if (staging_n < n) {
        if (staging) ID3D11Buffer_Release(staging);
        D3D11_BUFFER_DESC d = {0};
        d.ByteWidth = n * 4;
        d.Usage = D3D11_USAGE_STAGING;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        staging = NULL;
        if (FAILED(ID3D11Device_CreateBuffer(dev, &d, NULL, &staging))) { staging_n = 0; return; }
        staging_n = n;
    }
    K.S = (uint32_t)S; K.W = (uint32_t)W; K.H = (uint32_t)H;
    K.rd_x = (uint32_t)x0; K.rd_y = (uint32_t)y0; K.rd_w = (uint32_t)w; K.rd_h = (uint32_t)h;
    consts_put();
    bind_picture();
    ID3D11DeviceContext_CSSetShader(ctx, cs_read_out, NULL, 0);
    ID3D11DeviceContext_Dispatch(ctx, ((UINT)w + 15) / 16, ((UINT)h + 15) / 16, 1);
    D3D11_BOX box = {0, 0, 0, n * 4, 1, 1};
    ID3D11DeviceContext_CopySubresourceRegion(ctx, (ID3D11Resource *)staging, 0, 0, 0, 0, (ID3D11Resource *)b_tmp.buf, 0, &box);
    D3D11_MAPPED_SUBRESOURCE m;
    LARGE_INTEGER w0, w1, wf;                    /* (it waits for all the card has to do before: audio_out.c's log) */
    QueryPerformanceCounter(&w0);
    if (FAILED(ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)staging, 0, D3D11_MAP_READ, 0, &m))) return;
    QueryPerformanceCounter(&w1);
    QueryPerformanceFrequency(&wf);
    if (w1.QuadPart - w0.QuadPart > wf.QuadPart / 500) aout_waited("the graphics card", (double)(w1.QuadPart - w0.QuadPart) * 1000.0 / (double)wf.QuadPart);
    const uint32_t *src = m.pData;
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
    ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)staging, 0);
}

void rgpu_picture(int x, int y, int w, int h, int gaps, const uint8_t gamma8[256], uint32_t *out, int ow, int oh, int smooth) {
    if (!dev || w <= 0 || h <= 0) return;
    UINT n = (UINT)w * h;
    if (b_pic.n < n && (!buf_make(&b_pic, n, 4, 1, NULL) || !buf_make(&b_pmask, n, 4, 1, NULL))) return;
    int scaled = ow > 0 && oh > 0 && (ow != w || oh != h);
    if (scaled) {
        UINT n2 = (UINT)ow * oh;
        if (b_pic2.n < n2 && !buf_make(&b_pic2, n2, 4, 1, NULL)) return;
        n = n2;
    } else if (!b_pic2.buf && !buf_make(&b_pic2, 16, 4, 1, NULL))
        return;
    if (out && pic_staging_n < n) {
        if (pic_staging) ID3D11Buffer_Release(pic_staging);
        D3D11_BUFFER_DESC d = {0};
        d.ByteWidth = n * 4;
        d.Usage = D3D11_USAGE_STAGING;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        pic_staging = NULL;
        if (FAILED(ID3D11Device_CreateBuffer(dev, &d, NULL, &pic_staging))) { pic_staging_n = 0; return; }
        pic_staging_n = n;
    }
    static uint8_t last_gamma[256];
    static int gamma_set;
    if (!gamma_set || memcmp(last_gamma, gamma8, 256)) {
        uint32_t g[256];
        for (int i = 0; i < 256; i++) g[i] = gamma8[i];
        buf_put(&b_gamma, g, 256);
        memcpy(last_gamma, gamma8, 256);
        gamma_set = 1;
    }
    uint32_t pc[8] = {(uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, (uint32_t)S, (uint32_t)gaps, 0, 0};
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)cb_pic, 0, NULL, pc, 0, 0);
    K.S = (uint32_t)S; K.W = (uint32_t)W; K.H = (uint32_t)H;
    consts_put();
    uint32_t sc[4] = {(uint32_t)ow, (uint32_t)oh, (uint32_t)smooth, 0};
    ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)cb_scale, 0, NULL, sc, 0, 0);
    if (!b_tmp.buf) buf_make(&b_tmp, 16, 4, 1, NULL);
    ID3D11UnorderedAccessView *u[8] = {b_hl.uav, b_bare.uav, b_z.uav, b_zid.uav, b_tmp.uav, b_pic.uav, b_pmask.uav, b_pic2.uav};
    ID3D11DeviceContext_CSSetUnorderedAccessViews(ctx, 0, 8, u, NULL);
    ID3D11Buffer *cbs[3] = {cb, cb_pic, cb_scale};
    ID3D11DeviceContext_CSSetConstantBuffers(ctx, 0, 3, cbs);
    ID3D11ShaderResourceView *srv[6] = {b_ops.srv, b_vram.srv, b_pool.srv, b_tiles.srv, b_bins.srv, b_gamma.srv};
    ID3D11DeviceContext_CSSetShaderResources(ctx, 0, 6, srv);
    ID3D11DeviceContext_CSSetShader(ctx, cs_pic_color, NULL, 0);
    tq_mark(0);
    ID3D11DeviceContext_Dispatch(ctx, ((UINT)w + 15) / 16, ((UINT)h + 15) / 16, 1);
    extern int display_holes(void);
    if (gaps && display_holes()) {                 /* off: see display.c */
        ID3D11DeviceContext_CSSetShader(ctx, cs_holes_across, NULL, 0);
        ID3D11DeviceContext_Dispatch(ctx, ((UINT)h + 63) / 64, 1, 1);
        ID3D11DeviceContext_CSSetShader(ctx, cs_holes_down, NULL, 0);
        ID3D11DeviceContext_Dispatch(ctx, ((UINT)w + 63) / 64, 1, 1);
    }
    if (gaps) {
        ID3D11DeviceContext_CSSetShader(ctx, cs_cracks_across, NULL, 0);
        ID3D11DeviceContext_Dispatch(ctx, ((UINT)h + 63) / 64, 1, 1);
        ID3D11DeviceContext_CSSetShader(ctx, cs_cracks_down, NULL, 0);
        ID3D11DeviceContext_Dispatch(ctx, ((UINT)w + 63) / 64, 1, 1);
    }
    if (scaled) {
        ID3D11DeviceContext_CSSetShader(ctx, cs_pic_scale, NULL, 0);
        ID3D11DeviceContext_Dispatch(ctx, ((UINT)ow + 15) / 16, ((UINT)oh + 15) / 16, 1);
    }
    tq_mark(1);
    last_pic = scaled ? &b_pic2 : &b_pic;
    last_pw = scaled ? ow : w;
    last_ph = scaled ? oh : h;
    if (!out) return;                            /* shown from the card (rgpu_present) */
    if (pic_staging_n < n) {
        if (pic_staging) ID3D11Buffer_Release(pic_staging);
        D3D11_BUFFER_DESC d = {0};
        d.ByteWidth = n * 4;
        d.Usage = D3D11_USAGE_STAGING;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        pic_staging = NULL;
        if (FAILED(ID3D11Device_CreateBuffer(dev, &d, NULL, &pic_staging))) { pic_staging_n = 0; return; }
        pic_staging_n = n;
    }
    D3D11_BOX box = {0, 0, 0, n * 4, 1, 1};
    ID3D11DeviceContext_CopySubresourceRegion(ctx, (ID3D11Resource *)pic_staging, 0, 0, 0, 0,
                                              (ID3D11Resource *)(scaled ? b_pic2.buf : b_pic.buf), 0, &box);
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)pic_staging, 0, D3D11_MAP_READ, 0, &m))) return;
    memcpy(out, m.pData, (size_t)n * 4);
    ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)pic_staging, 0);
}

/* ------------------------------------------------------------ showing it
 * The picture straight from the card into the window (a swap chain), with
 * no trip back to the processor: reading a 4x picture back and handing it
 * to Windows' GDI took 10-15 ms a frame, most of a frame's 16.7. The swap
 * chain is GDI compatible, so the text drawn over the picture (hints,
 * messages, the F1 menu) is still drawn with GDI, on its back buffer. */
static const char present_hlsl[] =
    "StructuredBuffer<uint> pic : register(t0);\n"
    "cbuffer P : register(b0) { uint pw, ph, smooth, pad0; float dx, dy, dw, dh; };\n"
    "float4 vs(uint id : SV_VertexID) : SV_Position {\n"
    "    float2 p = float2((id << 1) & 2, id & 2);\n"
    "    return float4(p * float2(2, -2) + float2(-1, 1), 0, 1);\n"
    "}\n"
    "float3 px(int x, int y) {\n"
    "    x = clamp(x, 0, (int)pw - 1); y = clamp(y, 0, (int)ph - 1);\n"
    "    uint c = pic[(uint)y * pw + (uint)x];\n"
    "    return float3((c >> 16) & 255, (c >> 8) & 255, c & 255) / 255.0;\n"
    "}\n"
    "float4 ps(float4 pos : SV_Position) : SV_Target {\n"
    "    float2 q = (pos.xy - float2(dx, dy)) * float2(pw / dw, ph / dh);\n"
    "    if (!smooth || (abs(dw - pw) < 0.5 && abs(dh - ph) < 0.5)) return float4(px((int)floor(q.x), (int)floor(q.y)), 1);\n"
    "    float2 t = q - 0.5, f = frac(t); int2 i = (int2)floor(t);\n"
    "    float3 a = lerp(px(i.x, i.y), px(i.x + 1, i.y), f.x), b = lerp(px(i.x, i.y + 1), px(i.x + 1, i.y + 1), f.x);\n"
    "    return float4(lerp(a, b, f.y), 1);\n"
    "}\n";

static IDXGISwapChain *chain;
static ID3D11RenderTargetView *rtv;
static ID3D11VertexShader *vs_present;
static ID3D11PixelShader *ps_present;
static ID3D11Buffer *cb_present;
static Buf b_up;                                 /* a picture made on the processor (movies, 1x) */
static int chain_w, chain_h;
static HWND chain_hwnd;

static ID3DBlob *compile_blob(const char *entry, const char *target) {
    ID3DBlob *code = NULL, *err = NULL;
    HRESULT hr = d3d_compile(present_hlsl, sizeof present_hlsl - 1, "present", NULL, NULL, entry, target,
                             D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err);
    if (FAILED(hr)) {
        rt_log("gpu: shader %s: %s", entry, err ? (const char *)ID3D10Blob_GetBufferPointer(err) : "failed");
        if (err) ID3D10Blob_Release(err);
        return NULL;
    }
    if (err) ID3D10Blob_Release(err);
    return code;
}

static int make_rtv(void) {
    ID3D11Texture2D *bb = NULL;
    if (FAILED(IDXGISwapChain_GetBuffer(chain, 0, &IID_ID3D11Texture2D, (void **)&bb))) return 0;
    HRESULT hr = ID3D11Device_CreateRenderTargetView(dev, (ID3D11Resource *)bb, NULL, &rtv);
    ID3D11Texture2D_Release(bb);
    return SUCCEEDED(hr);
}

int rgpu_present_on(void *hwnd) {
    if (chain) return 1;
    if (!dev || !d3d_compile) return 0;
    ID3DBlob *v = compile_blob("vs", "vs_5_0"), *p = compile_blob("ps", "ps_5_0");
    int ok = v && p &&
             SUCCEEDED(ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(v), ID3D10Blob_GetBufferSize(v), NULL, &vs_present)) &&
             SUCCEEDED(ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(p), ID3D10Blob_GetBufferSize(p), NULL, &ps_present));
    if (v) ID3D10Blob_Release(v);
    if (p) ID3D10Blob_Release(p);
    if (!ok) return 0;
    D3D11_BUFFER_DESC cd = {0};
    cd.ByteWidth = 32;
    cd.Usage = D3D11_USAGE_DEFAULT;
    cd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(ID3D11Device_CreateBuffer(dev, &cd, NULL, &cb_present))) return 0;
    IDXGIDevice *xd = NULL;
    IDXGIAdapter *ad = NULL;
    IDXGIFactory *xf = NULL;
    if (FAILED(ID3D11Device_QueryInterface(dev, &IID_IDXGIDevice, (void **)&xd))) return 0;
    if (SUCCEEDED(IDXGIDevice_GetAdapter(xd, &ad))) IDXGIAdapter_GetParent(ad, &IID_IDXGIFactory, (void **)&xf);
    if (ad) IDXGIAdapter_Release(ad);
    IDXGIDevice_Release(xd);
    if (!xf) return 0;
    RECT r;
    GetClientRect((HWND)hwnd, &r);
    DXGI_SWAP_CHAIN_DESC d = {0};
    d.BufferDesc.Width = (UINT)(r.right > 0 ? r.right : 1);
    d.BufferDesc.Height = (UINT)(r.bottom > 0 ? r.bottom : 1);
    d.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;     /* what GDI draws on */
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 1;
    d.OutputWindow = (HWND)hwnd;
    d.Windowed = TRUE;
    d.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    d.Flags = DXGI_SWAP_CHAIN_FLAG_GDI_COMPATIBLE;
    HRESULT hr = IDXGIFactory_CreateSwapChain(xf, (IUnknown *)dev, &d, &chain);
    if (SUCCEEDED(hr)) IDXGIFactory_MakeWindowAssociation(xf, (HWND)hwnd, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
    IDXGIFactory_Release(xf);
    if (FAILED(hr)) { rt_log("gpu: no swap chain (%08lX): the picture goes through the processor", (unsigned long)hr); chain = NULL; return 0; }
    chain_w = (int)d.BufferDesc.Width;
    chain_h = (int)d.BufferDesc.Height;
    chain_hwnd = (HWND)hwnd;
    if (!make_rtv()) { IDXGISwapChain_Release(chain); chain = NULL; return 0; }
    rt_log("gpu: the picture is shown by the graphics card");
    return 1;
}

/* The title menu, the inventory, the settings and the messages over the
 * picture. Some cards' drivers refuse Windows' drawing on the picture, or
 * lose it: the menus were then simply not there, with the game's own hidden
 * underneath. Refused, or seen missing, a few times running: -1, and the
 * picture is shown the other way from then on. 0: not this once. 1: drawn.
 * Seen missing: every half second the corner's pixel is changed by a shade
 * nobody can see, and read back from the card some pictures later. */
#define OVER_TRIES 3
static ID3D11Texture2D *mark_tex;
static int mark_wait;                            /* pictures until the mark is read (0: none out) */
static uint32_t mark_want;
static int over_refused, over_lost;

static int mark_read(void) {                     /* 1 there, 0 missing, -1 not known yet */
    D3D11_MAPPED_SUBRESOURCE m;
    HRESULT hr = ID3D11DeviceContext_Map(ctx, (ID3D11Resource *)mark_tex, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &m);
    if (FAILED(hr)) return -1;
    uint32_t got = *(const uint32_t *)m.pData & 0xFFFFFF;
    ID3D11DeviceContext_Unmap(ctx, (ID3D11Resource *)mark_tex, 0);
    return got == mark_want;
}

static int draw_over(void (*overlay)(void *hdc, void *arg), void *arg) {
    static int since;
    if (mark_wait > 0 && --mark_wait == 0) {
        int r = mark_read();
        if (r < 0) mark_wait = 1;                /* (the next picture, then) */
        else if (r) over_lost = 0;
        else if (++over_lost >= OVER_TRIES) {
            rt_log("gpu: the menus drawn over the picture don't reach the screen on this card: shown through Windows instead");
            return -1;
        }
    }
    ID3D11Texture2D *bb = NULL;
    IDXGISurface1 *s = NULL;
    HDC hdc = NULL;
    int ok = 0;
    HRESULT hr = IDXGISwapChain_GetBuffer(chain, 0, &IID_ID3D11Texture2D, (void **)&bb);
    if (SUCCEEDED(hr)) hr = ID3D11Texture2D_QueryInterface(bb, &IID_IDXGISurface1, (void **)&s);
    if (SUCCEEDED(hr)) hr = IDXGISurface1_GetDC(s, FALSE, &hdc);
    if (SUCCEEDED(hr) && hdc) {
        int mark = 0;
        overlay(hdc, arg);
        if (++since >= 30 && !mark_wait) {
            COLORREF c = GetPixel(hdc, 0, 0);
            if (c != CLR_INVALID) {
                c ^= RGB(1, 1, 1);
                mark = SetPixelV(hdc, 0, 0, c) != 0;
                mark_want = (uint32_t)GetRValue(c) << 16 | (uint32_t)GetGValue(c) << 8 | GetBValue(c);
            }
            since = 0;
        }
        hr = IDXGISurface1_ReleaseDC(s, NULL);
        ok = SUCCEEDED(hr);
        if (ok && mark) {
            if (!mark_tex) {
                D3D11_TEXTURE2D_DESC d = {0};
                d.Width = d.Height = d.MipLevels = d.ArraySize = 1;
                d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
                d.SampleDesc.Count = 1;
                d.Usage = D3D11_USAGE_STAGING;
                d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                if (FAILED(ID3D11Device_CreateTexture2D(dev, &d, NULL, &mark_tex))) mark_tex = NULL;
            }
            if (mark_tex) {
                D3D11_BOX box = {0, 0, 0, 1, 1, 1};
                ID3D11DeviceContext_CopySubresourceRegion(ctx, (ID3D11Resource *)mark_tex, 0, 0, 0, 0, (ID3D11Resource *)bb, 0, &box);
                mark_wait = 4;
            }
        }
    }
    if (s) IDXGISurface1_Release(s);
    if (bb) ID3D11Texture2D_Release(bb);
    if (ok) { over_refused = 0; return 1; }
    if (++over_refused < OVER_TRIES) return 0;
    rt_log("gpu: the menus can't be drawn over the picture on this card (%08lX): shown through Windows instead", (unsigned long)hr);
    return -1;
}

int rgpu_present(const uint32_t *cpu, int pw, int ph, int dx, int dy, int dw, int dh, int smooth,
                 void (*overlay)(void *hdc, void *arg), void *arg) {
    if (!chain) return 0;
    RECT r;
    GetClientRect(chain_hwnd, &r);
    int cw = r.right > 0 ? r.right : 1, ch = r.bottom > 0 ? r.bottom : 1;
    if (cw != chain_w || ch != chain_h) {
        ID3D11DeviceContext_OMSetRenderTargets(ctx, 0, NULL, NULL);
        if (rtv) { ID3D11RenderTargetView_Release(rtv); rtv = NULL; }
        if (FAILED(IDXGISwapChain_ResizeBuffers(chain, 0, (UINT)cw, (UINT)ch, DXGI_FORMAT_UNKNOWN, DXGI_SWAP_CHAIN_FLAG_GDI_COMPATIBLE)) ||
            !make_rtv())
            return 0;
        chain_w = cw;
        chain_h = ch;
    }
    Buf *src = last_pic;
    if (cpu) {
        UINT n = (UINT)pw * ph;
        if (!buf_fit(&b_up, n, 4, 0)) return 0;
        buf_put(&b_up, cpu, n);
        src = &b_up;
    } else {
        pw = last_pw;
        ph = last_ph;
    }
    if (!src || !src->srv || pw <= 0 || ph <= 0) return 0;
    /* the picture's buffers were the compute shaders' outputs */
    ID3D11UnorderedAccessView *nu[8] = {0};
    ID3D11DeviceContext_CSSetUnorderedAccessViews(ctx, 0, 8, nu, NULL);
    const float black[4] = {0, 0, 0, 1};
    ID3D11DeviceContext_OMSetRenderTargets(ctx, 1, &rtv, NULL);
    ID3D11DeviceContext_ClearRenderTargetView(ctx, rtv, black);
    if (dw > 0 && dh > 0) {
        struct { uint32_t pw, ph, smooth, pad; float dx, dy, dw, dh; } c = {(uint32_t)pw, (uint32_t)ph, (uint32_t)smooth, 0,
                                                                             (float)dx, (float)dy, (float)dw, (float)dh};
        ID3D11DeviceContext_UpdateSubresource(ctx, (ID3D11Resource *)cb_present, 0, NULL, &c, 0, 0);
        D3D11_VIEWPORT vp = {(float)dx, (float)dy, (float)dw, (float)dh, 0, 1};
        ID3D11DeviceContext_RSSetViewports(ctx, 1, &vp);
        ID3D11DeviceContext_IASetInputLayout(ctx, NULL);
        ID3D11DeviceContext_IASetPrimitiveTopology(ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ID3D11DeviceContext_VSSetShader(ctx, vs_present, NULL, 0);
        ID3D11DeviceContext_PSSetShader(ctx, ps_present, NULL, 0);
        ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 1, &src->srv);
        ID3D11DeviceContext_PSSetConstantBuffers(ctx, 0, 1, &cb_present);
        ID3D11DeviceContext_Draw(ctx, 3, 0);
        ID3D11ShaderResourceView *ns = NULL;
        ID3D11DeviceContext_PSSetShaderResources(ctx, 0, 1, &ns);
    }
    ID3D11DeviceContext_OMSetRenderTargets(ctx, 0, NULL, NULL);
    if (overlay) {                               /* text over the picture, with GDI */
        int r = draw_over(overlay, arg);
        if (r < 0) return 0;                     /* (it doesn't get there: GDI shows everything, menus and all) */
        if (!r) return 1;                        /* (not this time: the last picture stays up rather than one without its menus) */
    }
    LARGE_INTEGER p0, p1, pf;
    QueryPerformanceCounter(&p0);
    HRESULT hr = IDXGISwapChain_Present(chain, 0, 0);
    QueryPerformanceCounter(&p1);
    QueryPerformanceFrequency(&pf);
    {
        double ms = (double)(p1.QuadPart - p0.QuadPart) * 1000.0 / (double)pf.QuadPart;
        present_sum_ms += ms;
        present_count++;
        if (ms > present_max_ms) present_max_ms = ms;
    }
    if (FAILED(hr)) { rt_log("gpu: showing the picture failed (%08lX)", (unsigned long)hr); return 0; }
    return 1;
}

int rgpu_present_active(void) { return chain != NULL; }

void rgpu_write(const uint16_t *hires, const uint16_t *low, const uint8_t *bare, const float *z, const uint32_t *zid) {
    if (!dev) return;
    size_t n = (size_t)W * H;
    uint32_t *t = malloc(n * 4);
    if (!t) return;
    for (size_t i = 0; i < n; i++) t[i] = hires[i] | ((uint32_t)low[i] << 16);
    buf_put(&b_hl, t, (UINT)n);
    for (size_t i = 0; i < n; i++) t[i] = bare[i];
    buf_put(&b_bare, t, (UINT)n);
    buf_put(&b_z, z, (UINT)n);
    buf_put(&b_zid, zid, (UINT)n);
    free(t);
}

#else
#include "render_gpu.h"
int rgpu_hd_add(const struct HdImg *im, uint32_t *offset) { (void)im; (void)offset; return 0; }
void rgpu_hd_reset(void) {}
void rgpu_hd_keep(unsigned texgen) { (void)texgen; }
int rgpu_target(int alt) { return !alt; }
void rgpu_frame_tick(void) {}
void rgpu_timing(double *a, double *b, double *c, double *d) { *a = *b = *c = *d = -1; }
int rgpu_init(int scale) { (void)scale; return 0; }
void rgpu_set_scale(int scale) { (void)scale; }
void rgpu_draw(const uint32_t *ops, int n, const uint16_t *pool, size_t npool, const uint16_t *vram, const GpuParams *gp) {
    (void)ops; (void)n; (void)pool; (void)npool; (void)vram; (void)gp;
}
void rgpu_copy(int sx, int sy, int dx, int dy, int w, int h, int mask_set, int mask_check) {
    (void)sx; (void)sy; (void)dx; (void)dy; (void)w; (void)h; (void)mask_set; (void)mask_check;
}
void rgpu_read(int x0, int y0, int w, int h, uint16_t *hires, uint16_t *low, uint8_t *bare, float *z) {
    (void)x0; (void)y0; (void)w; (void)h; (void)hires; (void)low; (void)bare; (void)z;
}
void rgpu_picture(int x, int y, int w, int h, int gaps, const uint8_t gamma8[256], uint32_t *out, int ow, int oh, int smooth) {
    (void)x; (void)y; (void)w; (void)h; (void)gaps; (void)gamma8; (void)out; (void)ow; (void)oh; (void)smooth;
}
void rgpu_write(const uint16_t *hires, const uint16_t *low, const uint8_t *bare, const float *z, const uint32_t *zid) {
    (void)hires; (void)low; (void)bare; (void)z; (void)zid;
}
int rgpu_present_on(void *hwnd) { (void)hwnd; return 0; }
int rgpu_present(const uint32_t *cpu, int pw, int ph, int dx, int dy, int dw, int dh, int smooth,
                 void (*overlay)(void *hdc, void *arg), void *arg) {
    (void)cpu; (void)pw; (void)ph; (void)dx; (void)dy; (void)dw; (void)dh; (void)smooth; (void)overlay; (void)arg;
    return 0;
}
int rgpu_present_active(void) { return 0; }
#endif

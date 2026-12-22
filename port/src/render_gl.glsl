// render_gpu.hlsl for OpenGL 4.3 compute shaders (render_gl.c): the same
// operations, line for line, for Linux. One source; render_gl.c puts
// "#version 430" and the entry's #define (E_draw, E_copy_out, ...) before it.
// Word offsets and flags: render_gpu.h. Keep the two in step.

#extension GL_ARB_gpu_shader_fp64 : enable

#define OPW 144u
#define GK_TRI 0u
#define GK_RECT 1u
#define GK_FILL 2u
#define GK_ZCLEAR 3u
#define GK_UPLOAD 4u

#define GO_KIND 0u
#define GO_FLAGS 1u
#define GO_TEX 2u
#define GO_CLUT 3u
#define GO_TWIN 4u
#define GO_X0 5u
#define GO_X1 6u
#define GO_Y0 7u
#define GO_Y1 8u
#define GO_UV 9u
#define GO_ID 10u
#define GO_COLOR 11u
#define GO_DU 12u
#define GO_DV 13u
#define GO_DR 14u
#define GO_DG 15u
#define GO_DB 16u
#define GO_RX 17u
#define GO_RY 18u
#define GO_RW 19u
#define GO_RH 20u
#define GO_U0V0 21u
#define GO_POOL 22u
#define GO_FILLC 23u
#define GO_BIAS 24u
#define GO_EX 28u
#define GO_EY 34u
#define GO_EC 40u
#define GO_MB 46u
#define GO_PL 52u
#define GO_SQ0 124u
#define GO_SQK 126u
#define GO_HD_OFFSET 128u
#define GO_HD_W 129u
#define GO_HD_H 130u
#define GO_HD_OX 131u
#define GO_HD_OY 132u
#define GO_HD_KX 133u
#define GO_HD_KY 134u

#define GF_TEX (1u << 0)
#define GF_RAW (1u << 1)
#define GF_SEMI (1u << 2)
#define GF_MSET (1u << 7)
#define GF_MCHK (1u << 8)
#define GF_GOUR (1u << 9)
#define GF_SMOOTH (1u << 11)
#define GF_PERSP (1u << 12)
#define GF_PCOL (1u << 13)
#define GF_ZUSE (1u << 14)
#define GF_ZTEST (1u << 15)
#define GF_ZWRITE (1u << 16)
#define GF_GUARD (1u << 17)
#define GF_MARGIN (1u << 18)
#define GF_FLIPX (1u << 19)
#define GF_FLIPY (1u << 20)
#define GF_SQ (1u << 21)
#define GF_ZT (1u << 22)
#define GF_BIGFILL (1u << 23)
#define GF_HD (1u << 24)
#define GF_UNDER (1u << 25)

#define HAS(f) ((fl & (f)) != 0u)

layout(std140, binding = 0) uniform Params {
    uint S, W, H, true_color;
    float depth_tol, cross_tol, margin_depth, depth_rel;
    uint far_page, depth_any, margin_any, ntiles;
    int cp_sx, cp_sy, cp_dx, cp_dy;
    uint cp_w, cp_h, cp_mset, cp_mchk;
    uint rd_x, rd_y, rd_w, rd_h;
};
layout(std140, binding = 1) uniform Pic {
    uint pic_x, pic_y, pic_w, pic_h;
    uint pic_s, pic_gaps, pad2, pad3;
};
layout(std140, binding = 2) uniform Scale {
    uint pic_ow, pic_oh, pic_smooth, pad4;
};

layout(std430, binding = 0) readonly buffer B0 { uint ops[]; };
layout(std430, binding = 1) readonly buffer B1 { uint vram[]; };
layout(std430, binding = 2) readonly buffer B2 { uint pool[]; };
layout(std430, binding = 3) readonly buffer B3 { uvec4 tiles[]; };
layout(std430, binding = 4) readonly buffer B4 { uint bins[]; };
layout(std430, binding = 5) readonly buffer B5 { uint hd_pixels[]; };
layout(std430, binding = 6) buffer B6 { uint hl[]; };
layout(std430, binding = 7) buffer B7 { uint bare[]; };
layout(std430, binding = 8) buffer B8 { float zb[]; };
layout(std430, binding = 9) buffer B9 { uint zid[]; };
layout(std430, binding = 10) buffer B10 { uint tmp[]; };
layout(std430, binding = 11) readonly buffer B11 { uint gamma8[]; };
layout(std430, binding = 12) buffer B12 { uint pic[]; };
layout(std430, binding = 13) buffer B13 { uint pmask[]; };
layout(std430, binding = 14) buffer B14 { uint pic2[]; };

int imod(int a, int m) { return a >= 0 ? a % m : m - 1 - (-a - 1) % m; }   // (% of a negative: undefined in GLSL)
int floordiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

#if defined(E_draw)
layout(local_size_x = 16, local_size_y = 16) in;

uint hv, lw, br, idv;
float zv;
uint ob, fl;

uint V(int x, int y) {
    uint i = uint((y & 511) * 1024 + (x & 1023));
    return (vram[i >> 1] >> ((i & 1u) * 16u)) & 0xFFFFu;
}
uint O(uint k) { return ops[ob + k]; }
int OI(uint k) { return int(ops[ob + k]); }
double OD(uint k) { return packDouble2x32(uvec2(ops[ob + k], ops[ob + k + 1u])); }
// precise: no fused multiply-adds, so these round as render.c's do
double PLV(uint k, double x, double y) {
    uint o = GO_PL + k * 6u;
    precise double v = OD(o) * x + OD(o + 2u) * y + OD(o + 4u);
    return v;
}

uint texel(int u, int v) {
    uint tw = O(GO_TWIN);
    int twmx = int(tw & 0xFFu), twmy = int((tw >> 8) & 0xFFu), twox = int((tw >> 16) & 0xFFu), twoy = int(tw >> 24);
    u &= 0xFF;
    v &= 0xFF;
    u = (u & ~(twmx * 8)) | ((twox & twmx) * 8);
    v = (v & ~(twmy * 8)) | ((twoy & twmy) * 8);
    uint t = O(GO_TEX), c = O(GO_CLUT);
    int tx = int(t & 0xFFFFu), ty = int(t >> 16), cx = int(c & 0xFFFFu), cy = int(c >> 16);
    int y = (ty + v) & 511;
    uint depth = (fl >> 5) & 3u;
    if (depth == 0u) {
        uint w = V(tx + (u >> 2), y);
        return V(cx + int((w >> uint((u & 3) * 4)) & 0xFu), cy);
    }
    if (depth == 1u) {
        uint w = V(tx + (u >> 1), y);
        return V(cx + int((w >> uint((u & 1) * 8)) & 0xFFu), cy);
    }
    return V(tx + u, y);
}

int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
int expand5(int c) { return (c << 3) | (c >> 2); }

void put(uint c, bool semi) {
    if (HAS(GF_MCHK) && (hv & 0x8000u) != 0u) return;
    if (semi) {
        int br5 = int(hv & 31u), bg = int((hv >> 5) & 31u), bb = int((hv >> 10) & 31u);
        int fr = int(c & 31u), fg = int((c >> 5) & 31u), fb = int((c >> 10) & 31u);
        int r, g, b;
        uint abr = (fl >> 3) & 3u;
        if (abr == 0u) { r = (br5 + fr) >> 1; g = (bg + fg) >> 1; b = (bb + fb) >> 1; }
        else if (abr == 1u) { r = br5 + fr; g = bg + fg; b = bb + fb; }
        else if (abr == 2u) { r = br5 - fr; g = bg - fg; b = bb - fb; }
        else { r = br5 + (fr >> 2); g = bg + (fg >> 2); b = bb + (fb >> 2); }
        r = clamp(r, 0, 31); g = clamp(g, 0, 31); b = clamp(b, 0, 31);
        c = (c & 0x8000u) | uint(r) | uint(g << 5) | uint(b << 10);
    }
    hv = c | (HAS(GF_MSET) ? 0x8000u : 0u);
    if (!semi) br = 0u;
    lw = 0u;
    if (!HAS(GF_ZT)) zv = -1.0;
}

void put8(int r, int g, int b, bool stp, bool semi) {
    if (HAS(GF_MCHK) && (hv & 0x8000u) != 0u) return;
    r = clamp8(r); g = clamp8(g); b = clamp8(b);
    if (semi) {
        int c5[3] = int[3](int(hv & 31u), int((hv >> 5) & 31u), int((hv >> 10) & 31u));
        int bk[3];
        for (int k = 0; k < 3; k++)
            bk[k] = (lw & 0x8000u) != 0u ? (c5[k] << 3) | int((lw >> uint(3 * k)) & 7u) : (c5[k] << 3) | (c5[k] >> 2);
        uint abr = (fl >> 3) & 3u;
        if (abr == 0u) { r = (bk[0] + r) >> 1; g = (bk[1] + g) >> 1; b = (bk[2] + b) >> 1; }
        else if (abr == 1u) { r = bk[0] + r; g = bk[1] + g; b = bk[2] + b; }
        else if (abr == 2u) { r = bk[0] - r; g = bk[1] - g; b = bk[2] - b; }
        else { r = bk[0] + (r >> 2); g = bk[1] + (g >> 2); b = bk[2] + (b >> 2); }
        r = clamp8(r); g = clamp8(g); b = clamp8(b);
    }
    hv = (stp ? 0x8000u : 0u) | uint(r >> 3) | uint((g >> 3) << 5) | uint((b >> 3) << 10) | (HAS(GF_MSET) ? 0x8000u : 0u);
    lw = 0x8000u | uint(r & 7) | uint((g & 7) << 3) | uint((b & 7) << 6);
    if (!semi) br = 0u;
    if (!HAS(GF_ZT)) zv = -1.0;
}

void shade(int r, int g, int b, int u, int v) {
    if (true_color != 0u) {
        if (HAS(GF_TEX)) {
            uint t = texel(u, v);
            if (t == 0u) return;
            int tr = expand5(int(t & 31u)), tg = expand5(int((t >> 5) & 31u)), tb = expand5(int((t >> 10) & 31u));
            if (!HAS(GF_RAW)) { tr = (tr * r + 64) >> 7; tg = (tg * g + 64) >> 7; tb = (tb * b + 64) >> 7; }
            put8(tr, tg, tb, (t & 0x8000u) != 0u, HAS(GF_SEMI) && (t & 0x8000u) != 0u);
        } else
            put8(r, g, b, false, HAS(GF_SEMI));
        return;
    }
    if (HAS(GF_TEX)) {
        uint t = texel(u, v);
        if (t == 0u) return;
        if (!HAS(GF_RAW)) {
            int tr = int(t & 31u) * r, tg = int((t >> 5) & 31u) * g, tb = int((t >> 10) & 31u) * b;
            tr = tr < 0 ? 0 : tr >> 7; tg = tg < 0 ? 0 : tg >> 7; tb = tb < 0 ? 0 : tb >> 7;
            tr = min(tr, 31); tg = min(tg, 31); tb = min(tb, 31);
            t = (t & 0x8000u) | uint(tr) | uint(tg << 5) | uint(tb << 10);
        }
        put(t, HAS(GF_SEMI) && (t & 0x8000u) != 0u);
    } else
        put(uint((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)), HAS(GF_SEMI));
}

const uint bayer4[16] = uint[16](0u, 8u, 2u, 10u, 12u, 4u, 14u, 6u, 3u, 11u, 1u, 9u, 15u, 7u, 13u, 5u);

bool smooth_texel(float U, float V2, vec4 lo, out vec3 rgb, out bool stp) {
    rgb = vec3(0.0);
    stp = false;
    uint n = texel(int(U), int(V2));
    if (n == 0u) return false;
    float x_lo = lo.x + 0.5, x_hi = lo.y - 0.5, y_lo = lo.z + 0.5, y_hi = lo.w - 0.5;
    if (x_hi >= x_lo) U = U < x_lo ? x_lo : U > x_hi ? x_hi : U;
    if (y_hi >= y_lo) V2 = V2 < y_lo ? y_lo : V2 > y_hi ? y_hi : V2;
    U -= 0.5; V2 -= 0.5;
    int u0 = int(floor(U)), v0 = int(floor(V2));
    float au = U - float(u0), av = V2 - float(v0);
    uint q[4] = uint[4](texel(u0, v0), texel(u0 + 1, v0), texel(u0, v0 + 1), texel(u0 + 1, v0 + 1));
    float wt[4] = float[4]((1.0 - au) * (1.0 - av), au * (1.0 - av), (1.0 - au) * av, au * av);
    precise float r = 0.0, g = 0.0, b = 0.0, sum = 0.0;
    for (int i = 0; i < 4; i++) {
        if (q[i] == 0u) continue;
        r += wt[i] * float(q[i] & 31u);
        g += wt[i] * float((q[i] >> 5) & 31u);
        b += wt[i] * float((q[i] >> 10) & 31u);
        sum += wt[i];
    }
    if (sum <= 0.0) { r = float(n & 31u); g = float((n >> 5) & 31u); b = float((n >> 10) & 31u); sum = 1.0; }
    const float k = 255.0 / 31.0;
    rgb = vec3(r / sum * k, g / sum * k, b / sum * k);
    stp = (n & 0x8000u) != 0u;
    return true;
}

uint hd_pixel(int x, int y) {
    int w = OI(GO_HD_W), h = OI(GO_HD_H);
    return hd_pixels[O(GO_HD_OFFSET) + uint(clamp(y, 0, h - 1) * w + clamp(x, 0, w - 1))];
}

bool hd_texel(float U, float V2, vec4 lo, out vec3 rgb, out bool stp) {
    rgb = vec3(0.0); stp = false;
    float ox = uintBitsToFloat(O(GO_HD_OX)), oy = uintBitsToFloat(O(GO_HD_OY));
    float kx = uintBitsToFloat(O(GO_HD_KX)), ky = uintBitsToFloat(O(GO_HD_KY));
    precise float fx = ox + U * kx, fy = oy + V2 * ky;
    uint n = hd_pixel(int(fx), int(fy)), alpha = n >> 24;
    if (alpha < 64u) return false;
    precise float x_lo = ox + lo.x * kx + 0.5, x_hi = ox + lo.y * kx - 0.5;
    precise float y_lo = oy + lo.z * ky + 0.5, y_hi = oy + lo.w * ky - 0.5;
    if (x_hi >= x_lo) fx = fx < x_lo ? x_lo : fx > x_hi ? x_hi : fx;
    if (y_hi >= y_lo) fy = fy < y_lo ? y_lo : fy > y_hi ? y_hi : fy;
    fx -= 0.5; fy -= 0.5;
    int x0 = int(floor(fx)), y0 = int(floor(fy));
    float ax = fx - float(x0), ay = fy - float(y0);
    uint q[4] = uint[4](hd_pixel(x0, y0), hd_pixel(x0 + 1, y0), hd_pixel(x0, y0 + 1), hd_pixel(x0 + 1, y0 + 1));
    float wt[4] = float[4]((1.0 - ax) * (1.0 - ay), ax * (1.0 - ay), (1.0 - ax) * ay, ax * ay);
    precise float r = 0.0, g = 0.0, b = 0.0, sum = 0.0;
    for (int i = 0; i < 4; i++) {
        if ((q[i] >> 24) < 64u) continue;
        r += wt[i] * float(q[i] & 255u);
        g += wt[i] * float((q[i] >> 8) & 255u);
        b += wt[i] * float((q[i] >> 16) & 255u);
        sum += wt[i];
    }
    if (sum <= 0.0) { r = float(n & 255u); g = float((n >> 8) & 255u); b = float((n >> 16) & 255u); sum = 1.0; }
    rgb = vec3(r / sum, g / sum, b / sum);
    stp = alpha < 192u;
    return true;
}

void shade_smooth(int r, int g, int b, float U, float V2, vec4 lo, int x, int y) {
    vec3 c;
    bool stp;
    if (HAS(GF_HD)) { if (!hd_texel(U, V2, lo, c, stp)) return; }
    else if (!smooth_texel(U, V2, lo, c, stp)) return;
    if (HAS(GF_SEMI) && !stp && (texel(int(U), int(V2)) & 0x8000u) != 0u) stp = true;
    if (!HAS(GF_RAW)) c *= vec3(float(r), float(g), float(b)) * (1.0 / 128.0);
    if (true_color != 0u) {
        put8(int(c.x + 0.5), int(c.y + 0.5), int(c.z + 0.5), stp, HAS(GF_SEMI) && stp);
        return;
    }
    float dt = (float(bayer4[(y & 3) * 4 + (x & 3)]) + 0.5) * (1.0 / 16.0) - (HAS(GF_HD) ? 0.0 : 0.5);
    precise float f0 = c.x * (31.0 / 255.0) + dt, f1 = c.y * (31.0 / 255.0) + dt, f2 = c.z * (31.0 / 255.0) + dt;
    int o0 = clamp(int(f0), 0, 31), o1 = clamp(int(f1), 0, 31), o2 = clamp(int(f2), 0, 31);
    put((stp ? 0x8000u : 0u) | uint(o0) | uint(o1 << 5) | uint(o2 << 10), HAS(GF_SEMI) && stp);
}

bool same_object(uint a, uint b) {
    if ((a >> 21) != 0u && (b >> 21) != 0u && a != 0xFFFFFFFFu && b != 0xFFFFFFFFu) return (a >> 21) == (b >> 21);
    return a == b;
}

void tri(int x, int y) {
    int x0 = OI(GO_X0);
    if (x < x0 || x > OI(GO_X1) || y < OI(GO_Y0) || y > OI(GO_Y1)) return;
    double X = double(x) * 256.0LF, Y = double(y) * 256.0LF;
    precise double w0 = OD(GO_EX) * X + OD(GO_EY) * Y + OD(GO_EC);
    precise double w1 = OD(GO_EX + 2u) * X + OD(GO_EY + 2u) * Y + OD(GO_EC + 2u);
    precise double w2 = OD(GO_EX + 4u) * X + OD(GO_EY + 4u) * Y + OD(GO_EC + 4u);
    int core = (w0 + double(OI(GO_BIAS)) >= 0.0LF && w1 + double(OI(GO_BIAS + 1u)) >= 0.0LF && w2 + double(OI(GO_BIAS + 2u)) >= 0.0LF) ? 1 : 0;
    double wz = HAS(GF_ZUSE) ? PLV(5u, double(x), double(y)) : 0.0LF;
    if (core == 0 && HAS(GF_MARGIN) && w0 + OD(GO_MB) >= 0.0LF && w1 + OD(GO_MB + 2u) >= 0.0LF && w2 + OD(GO_MB + 4u) >= 0.0LF &&
        (margin_any != 0u || zv == 0.0 || 1.0 / zv - 1.0 / float(wz) > (HAS(GF_GUARD) ? margin_depth : 0.0)))
        core = 2;
    if (core == 0) return;
    bool persp = HAS(GF_PERSP), pcol = HAS(GF_PCOL), tex = HAS(GF_TEX);
    double qwv = (persp || pcol) ? PLV(6u, double(x), double(y)) : 0.0LF;
    double iz = (persp || pcol) && qwv > 0.0LF ? 1.0LF / qwv : 0.0LF;
    int u = 0, vv = 0;
    if (tex) {
        if (persp && qwv > 0.0LF) {
            u = int(PLV(7u, double(x), double(y)) * iz * 65536.0LF) + 64;
            vv = int(PLV(8u, double(x), double(y)) * iz * 65536.0LF) + 64;
        } else {
            u = int(PLV(3u, double(x0), double(y)) * 65536.0LF) + 64 + (x - x0) * OI(GO_DU);
            vv = int(PLV(4u, double(x0), double(y)) * 65536.0LF) + 64 + (x - x0) * OI(GO_DV);
        }
    }
    uint uvb = O(GO_UV);
    int umin = int(uvb & 0xFFu), umax = int((uvb >> 8) & 0xFFu), vmin = int((uvb >> 16) & 0xFFu), vmax = int(uvb >> 24);
    int tu = clamp(u >> 16, umin, umax), tv = clamp(vv >> 16, vmin, vmax);
    bool semi = HAS(GF_SEMI), zwrite = HAS(GF_ZWRITE), ztest = HAS(GF_ZTEST);
    uint id = O(GO_ID);
    if (zwrite && !ztest && core == 1 && !semi && (!tex || texel(tu, tv) != 0u)) { zv = float(wz); idv = id; }
    if (ztest) {
        float zs = zv;
        if (float(wz) > zs * 0.88 && float(wz) < zs) {
            precise float behind = 1.0 / float(wz) - 1.0 / zs;
            precise float tol = depth_rel / zs;
            if (tol < depth_tol) tol = depth_tol;
            if (behind > tol && (same_object(idv, id) || depth_any != 0u)) return;
            if (cross_tol > 0.0 && !semi && behind > cross_tol && behind > tol) return;
        } else if (HAS(GF_UNDER) && float(wz) <= zs * 0.82 && !semi) {
            return;
        } else if (far_page != 0u && float(wz) <= zs * 0.88 && !semi && id != 0xFFFFFFFFu &&
                   idv != 0xFFFFFFFFu && ((idv ^ id) & 0x1Fu) == 0u)
            return;
        if (zwrite && core == 1 && !semi && (!tex || texel(tu, tv) != 0u)) { zv = float(wz); idv = id; }
    }
    uint col = O(GO_COLOR);
    int cr = int(col & 0xFFu), cg = int((col >> 8) & 0xFFu), cb = int((col >> 16) & 0xFFu);
    if (pcol && qwv > 0.0LF) {
        cr = clamp8(int(PLV(9u, double(x), double(y)) * iz + 0.5LF));
        cg = clamp8(int(PLV(10u, double(x), double(y)) * iz + 0.5LF));
        cb = clamp8(int(PLV(11u, double(x), double(y)) * iz + 0.5LF));
    } else if (HAS(GF_GOUR)) {
        cr = clamp8((int(PLV(0u, double(x0), double(y)) * 65536.0LF) + 32768 + (x - x0) * OI(GO_DR)) >> 16);
        cg = clamp8((int(PLV(1u, double(x0), double(y)) * 65536.0LF) + 32768 + (x - x0) * OI(GO_DG)) >> 16);
        cb = clamp8((int(PLV(2u, double(x0), double(y)) * 65536.0LF) + 32768 + (x - x0) * OI(GO_DB)) >> 16);
    }
    if (HAS(GF_SMOOTH | GF_HD)) {
        float U = float(u) * (1.0 / 65536.0), V2 = float(vv) * (1.0 / 65536.0);
        float ulo = float(umin), uhi = float(umax) + 0.999, vlo = float(vmin), vhi = float(vmax) + 0.999;
        U = U < ulo ? ulo : U > uhi ? uhi : U;
        V2 = V2 < vlo ? vlo : V2 > vhi ? vhi : V2;
        shade_smooth(cr, cg, cb, U, V2, vec4(ulo, float(umax) + 1.0, vlo, float(vmax) + 1.0), x, y);
    } else
        shade(cr, cg, cb, tu, tv);
}

void rect(int x, int y) {
    if (x < OI(GO_X0) || x > OI(GO_X1) || y < OI(GO_Y0) || y > OI(GO_Y1)) return;
    int s = int(S);
    int x0 = OI(GO_RX) * s, y0 = OI(GO_RY) * s;
    int j = floordiv(y - y0, s);
    int i;
    if (HAS(GF_SQ)) {
        i = int(floor((double(x) + 0.5LF - OD(GO_SQ0)) * OD(GO_SQK)));
        if (i < 0 || i >= OI(GO_RW)) return;
    } else
        i = floordiv(x - x0, s);
    uint uv0 = O(GO_U0V0);
    int u0 = int(uv0 & 0xFFFFu), v0 = int(uv0 >> 16);
    int u = HAS(GF_FLIPX) ? u0 - i : u0 + i;
    int v = HAS(GF_FLIPY) ? v0 - j : v0 + j;
    uint col = O(GO_COLOR);
    if (HAS(GF_HD)) {
        float fi = HAS(GF_SQ) ? float((double(x) + 0.5LF - OD(GO_SQ0)) * OD(GO_SQK)) : (float(x - x0) + 0.5) / float(s);
        float fj = (float(y - y0) + 0.5) / float(s);
        fi -= float(i); fj -= float(j);
        vec4 lo = vec4(float(HAS(GF_FLIPX) ? u0 - OI(GO_RW) + 1 : u0), float(HAS(GF_FLIPX) ? u0 + 1 : u0 + OI(GO_RW)),
                       float(HAS(GF_FLIPY) ? v0 - OI(GO_RH) + 1 : v0), float(HAS(GF_FLIPY) ? v0 + 1 : v0 + OI(GO_RH)));
        shade_smooth(int(col & 255u), int((col >> 8) & 255u), int((col >> 16) & 255u),
                     float(u) + (HAS(GF_FLIPX) ? 1.0 - fi : fi), float(v) + (HAS(GF_FLIPY) ? 1.0 - fj : fj), lo, x, y);
    } else
        shade(int(col & 0xFFu), int((col >> 8) & 0xFFu), int((col >> 16) & 0xFFu), u, v);
}

bool in_area(int x, int y, out int col, out int row) {
    int s = int(S);
    int rx = imod(x - OI(GO_RX) * s, int(W)), ry = imod(y - OI(GO_RY) * s, int(H));
    col = rx / s;
    row = ry / s;
    return rx < OI(GO_RW) * s && ry < OI(GO_RH) * s;
}

void main() {
    uvec3 g = gl_WorkGroupID, l = gl_LocalInvocationID;
    uint ti = g.y * 32768u + g.x;
    if (ti >= ntiles) return;
    uvec4 T = tiles[ti];
    int x = int(T.x * 16u + l.x), y = int(T.y * 16u + l.y);
    uint i = uint(y) * W + uint(x);
    uint h = hl[i];
    hv = h & 0xFFFFu;
    lw = h >> 16;
    br = bare[i];
    zv = zb[i];
    idv = zid[i];
    for (uint k = 0u; k < T.w; k++) {
        ob = bins[T.z + k] * OPW;
        fl = O(GO_FLAGS);
        uint kind = O(GO_KIND);
        if (kind == GK_TRI) tri(x, y);
        else if (kind == GK_RECT) rect(x, y);
        else {
            int c, r;
            if (!in_area(x, y, c, r)) continue;
            if (kind == GK_FILL) { hv = O(GO_FILLC); lw = 0u; zv = 0.0; br = HAS(GF_BIGFILL) ? 1u : 0u; }
            else if (kind == GK_ZCLEAR) zv = 0.0;
            else { hv = pool[O(GO_POOL) + uint(r * OI(GO_RW) + c)] & 0xFFFFu; lw = 0u; br = 0u; zv = -1.0; }
        }
    }
    hl[i] = hv | (lw << 16);
    bare[i] = br;
    zb[i] = zv;
    zid[i] = idv;
}
#endif

#if defined(E_copy_out)
layout(local_size_x = 16, local_size_y = 16) in;
void main() {
    uvec3 t = gl_GlobalInvocationID;
    if (t.x >= cp_w || t.y >= cp_h) return;
    uint sx = uint(imod(cp_sx + int(t.x), int(W))), sy = uint(imod(cp_sy + int(t.y), int(H)));
    tmp[t.y * cp_w + t.x] = hl[sy * W + sx];
}
#endif

#if defined(E_copy_in)
layout(local_size_x = 16, local_size_y = 16) in;
void main() {
    uvec3 t = gl_GlobalInvocationID;
    if (t.x >= cp_w || t.y >= cp_h) return;
    uint dx = uint(imod(cp_dx + int(t.x), int(W))), dy = uint(imod(cp_dy + int(t.y), int(H)));
    uint i = dy * W + dx;
    if (cp_mchk != 0u && (hl[i] & 0x8000u) != 0u) return;
    uint s = tmp[t.y * cp_w + t.x];
    hl[i] = s | (cp_mset != 0u ? 0x8000u : 0u);
    bare[i] = 0u;
    zb[i] = -1.0;
}
#endif

#if defined(E_read_out)
layout(local_size_x = 16, local_size_y = 16) in;
void main() {
    uvec3 t = gl_GlobalInvocationID;
    if (t.x >= rd_w || t.y >= rd_h) return;
    uint x = (rd_x + t.x) % W, y = (rd_y + t.y) % H;
    uint i = y * W + x, o = (t.y * rd_w + t.x) * 3u;
    tmp[o] = hl[i];
    tmp[o + 1u] = bare[i];
    tmp[o + 2u] = floatBitsToUint(zb[i]);
}
#endif

// ------------------------------------------------------------ the picture shown
uint src_at(uint x, uint y) { return ((pic_y + y) % H) * W + (pic_x + x) % W; }
#define HOLE_BEHIND 64.0

#if defined(E_pic_color)
layout(local_size_x = 16, local_size_y = 16) in;
void main() {
    uvec3 t = gl_GlobalInvocationID;
    if (t.x >= pic_w || t.y >= pic_h) return;
    uint i = src_at(t.x, t.y);
    uint h = hl[i], c = h & 0xFFFFu, e = h >> 16;
    uint r, g, b;
    if ((e & 0x8000u) != 0u) {
        r = ((c & 31u) << 3) | (e & 7u); g = (((c >> 5) & 31u) << 3) | ((e >> 3) & 7u); b = (((c >> 10) & 31u) << 3) | ((e >> 6) & 7u);
    } else {
        r = (c & 31u) << 3; g = ((c >> 5) & 31u) << 3; b = ((c >> 10) & 31u) << 3;
        r |= r >> 5; g |= g >> 5; b |= b >> 5;
    }
    pic[t.y * pic_w + t.x] = gamma8[b] | (gamma8[g] << 8) | (gamma8[r] << 16);
    pmask[t.y * pic_w + t.x] = bare[i];
}
#endif

#if defined(E_holes_across)
layout(local_size_x = 64) in;
void main() {
    uint y = gl_GlobalInvocationID.x;
    if (y >= pic_h) return;
    int Wp = int(pic_w), maxrun = int(pic_s) - 1;
    uint o = y * pic_w;
    for (int x = 0; x < Wp - 1; ) {
        float z = zb[src_at(uint(x), y)];
        if (z <= 0.0) { x++; continue; }
        float iz = 1.0 / z, far = 1.0 / (iz + HOLE_BEHIND);
        int j = x + 1;
        while (j < Wp && j - x - 1 < maxrun) {
            float zj = zb[src_at(uint(j), y)];
            if (zj < 0.0 || zj >= far) break;
            j++;
        }
        if (j > x + 1 && j < Wp) {
            float ze = zb[src_at(uint(j), y)];
            if (ze > 0.0 && abs(1.0 / ze - iz) < HOLE_BEHIND) {
                for (int k = x + 1; k < j; k++) pic[o + uint(k)] = pic[o + uint(x)];
                x = j;
                continue;
            }
        }
        x++;
    }
}
#endif

#if defined(E_holes_down)
layout(local_size_x = 64) in;
void main() {
    uint x = gl_GlobalInvocationID.x;
    if (x >= pic_w) return;
    int maxrun = int(pic_s) - 1, last_y = -1, run_y = -1;
    float last_z = 0.0;
    for (int y = 0; y < int(pic_h); y++) {
        float z = zb[src_at(x, uint(y))];
        if (z < 0.0) { last_y = run_y = -1; continue; }
        if (last_y >= 0 && (z == 0.0 || 1.0 / z - 1.0 / last_z > HOLE_BEHIND)) {
            if (run_y < 0) run_y = y;
            if (y - run_y + 1 > maxrun) last_y = run_y = -1;
            continue;
        }
        if (z == 0.0) continue;
        int r = run_y;
        if (r >= 0 && abs(1.0 / z - 1.0 / last_z) < HOLE_BEHIND) {
            uint c = pic[uint(r - 1) * pic_w + x];
            for (int k = r; k < y; k++) pic[uint(k) * pic_w + x] = c;
        }
        last_z = z; last_y = y; run_y = -1;
    }
}
#endif

#if defined(E_cracks_across)
layout(local_size_x = 64) in;
void main() {
    uint y = gl_GlobalInvocationID.x;
    if (y >= pic_h) return;
    int Wp = int(pic_w), s = int(pic_s);
    uint o = y * pic_w;
    for (int x = 1; x < Wp; ) {
        if (pmask[o + uint(x)] == 0u) { x++; continue; }
        int e = x;
        while (e < Wp && pmask[o + uint(e)] != 0u) e++;
        if (e < Wp && pmask[o + uint(x - 1)] == 0u && e - x <= s && zb[src_at(uint(x - 1), y)] > 0.0 && zb[src_at(uint(e), y)] > 0.0)
            for (int k = x; k < e; k++) { pic[o + uint(k)] = pic[o + uint(x - 1)]; pmask[o + uint(k)] = 0u; }
        x = e;
    }
}
#endif

#if defined(E_cracks_down)
layout(local_size_x = 64) in;
void main() {
    uint x = gl_GlobalInvocationID.x;
    if (x >= pic_w) return;
    int s = int(pic_s), start = -1;
    for (int y = 0; y <= int(pic_h); y++) {
        bool b = y < int(pic_h) && pmask[uint(y) * pic_w + x] != 0u;
        if (b) { if (start < 0) start = y; continue; }
        int st = start;
        if (st < 0) continue;
        start = -1;
        if (st > 0 && y < int(pic_h) && y - st <= s && zb[src_at(x, uint(st - 1))] > 0.0 && zb[src_at(x, uint(y))] > 0.0) {
            uint c = pic[uint(st - 1) * pic_w + x];
            for (int k = st; k < y; k++) pic[uint(k) * pic_w + x] = c;
        }
    }
}
#endif

#if defined(E_pic_scale)
layout(local_size_x = 16, local_size_y = 16) in;
int taps(uint o, uint n_in, uint n_out, out int first, out float w[10]) {
    float k = float(n_in) / float(n_out);
    int i;
    for (i = 0; i < 10; i++) w[i] = 0.0;
    if (pic_smooth == 0u) {
        first = min(int((float(o) + 0.5) * k), int(n_in) - 1);
        w[0] = 1.0;
        return 1;
    }
    if (k >= 1.0) {
        float a = float(o) * k, b = a + k;
        first = int(floor(a));
        int last = min(int(ceil(b)) - 1, int(n_in) - 1), n = min(last - first + 1, 10);
        float sum = 0.0;
        for (i = 0; i < n; i++) {
            float lo = max(a, float(first + i)), hi = min(b, float(first + i + 1));
            w[i] = max(hi - lo, 0.0);
            sum += w[i];
        }
        for (i = 0; i < n; i++) w[i] /= sum;
        return n;
    }
    float c = (float(o) + 0.5) * k - 0.5;
    first = int(floor(c));
    float f = c - float(first);
    w[0] = 1.0 - f;
    w[1] = f;
    if (first < 0) { first = 0; w[0] = 1.0; w[1] = 0.0; }
    if (first >= int(n_in) - 1) { first = int(n_in) - 1; w[0] = 1.0; w[1] = 0.0; }
    return 2;
}

void main() {
    uvec3 t = gl_GlobalInvocationID;
    if (t.x >= pic_ow || t.y >= pic_oh) return;
    int fx, fy;
    float wx[10], wy[10];
    int nx = taps(t.x, pic_w, pic_ow, fx, wx), ny = taps(t.y, pic_h, pic_oh, fy, wy);
    vec3 acc = vec3(0.0);
    for (int j = 0; j < ny; j++) {
        if (wy[j] <= 0.0) continue;
        uint row = uint(min(fy + j, int(pic_h) - 1)) * pic_w;
        for (int i = 0; i < nx; i++) {
            if (wx[i] <= 0.0) continue;
            uint c = pic[row + uint(min(fx + i, int(pic_w) - 1))];
            acc += wx[i] * wy[j] * vec3(float((c >> 16) & 255u), float((c >> 8) & 255u), float(c & 255u));
        }
    }
    uvec3 v = uvec3(clamp(acc + 0.5, 0.0, 255.0));
    pic2[t.y * pic_ow + t.x] = v.z | (v.y << 8) | (v.x << 16);
}
#endif

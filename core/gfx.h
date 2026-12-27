// CPU だけで描く小さな 2D 描画(アンチエイリアス付き)。全 OS で同じ見た目になる。
#pragma once
#include "base.h"
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_assert(x) ((void)0)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_truetype.h"
#pragma GCC diagnostic pop
extern "C" { extern const unsigned char font_body[]; extern const unsigned int font_body_len; extern const unsigned char font_head[]; extern const unsigned int font_head_len; }
namespace st {
typedef uint32_t Col; // 0xAARRGGBB
inline Col rgba(Col c, float a) { return (c & 0xFFFFFF) | (Col)(clampv(a, 0.f, 1.f) * 255.f + .5f) << 24; }
inline Col mixc(Col a, Col b, float t) { t = clampv(t, 0.f, 1.f); Col r = 0; for (int s = 0; s < 32; s += 8) { float x = (float)((a >> s) & 255), y = (float)((b >> s) & 255); r |= (Col)(x + (y - x) * t + .5f) << s; } return r; }
struct Paint { Col a, b; float x0, y0, x1, y1; bool grad; };
inline Paint solid(Col c) { return Paint{c, c, 0, 0, 1, 0, false}; }
inline Paint lin(Col a, Col b, float x0, float y0, float x1, float y1) { return Paint{a, b, x0, y0, x1, y1, true}; }
struct Pt { float x, y; };

struct Canvas {
    Col* px = nullptr; int w = 0, h = 0, stride = 0; float s = 1;
    int cx0 = 0, cy0 = 0, cx1 = 0, cy1 = 0;
    Vec<float> acc; Vec<Pt> path; Vec<int> subs;
    void begin(Col* p, int W, int H, int str, float scale) { px = p; w = W; h = H; stride = str; s = scale; noClip(); }
    void noClip() { cx0 = cy0 = 0; cx1 = w; cy1 = h; }
    void clip(float x, float y, float W, float H) { cx0 = clampv((int)(x * s), 0, w); cy0 = clampv((int)(y * s), 0, h); cx1 = clampv((int)ceilf((x + W) * s), 0, w); cy1 = clampv((int)ceilf((y + H) * s), 0, h); }
    static inline Col over(Col d, Col c, unsigned a) { // a: 0..255
        unsigned ia = 255 - a, rb = (d & 0xFF00FF) * ia + (c & 0xFF00FF) * a, g = (d & 0xFF00) * ia + (c & 0xFF00) * a;
        rb = (rb + 0x800080 + ((rb >> 8) & 0xFF00FF)) >> 8; g = (g + 0x8000 + ((g >> 8) & 0xFF00)) >> 8;
        return 0xFF000000u | (rb & 0xFF00FF) | (g & 0xFF00); }
    // ---- パス ----
    void reset() { path.clear(); subs.clear(); }
    void move(float x, float y) { subs.push(path.n); path.push(Pt{x * s, y * s}); }
    void line(float x, float y) { path.push(Pt{x * s, y * s}); }
    void quad(float cx, float cy, float x, float y) { Pt a = path[path.n - 1]; cx *= s; cy *= s; x *= s; y *= s; for (int i = 1; i <= 12; i++) { float t = i / 12.f, u = 1 - t; path.push(Pt{u * u * a.x + 2 * u * t * cx + t * t * x, u * u * a.y + 2 * u * t * cy + t * t * y}); } }
    void arcTo(float cx, float cy, float r, float a0, float a1) { int n = clampv((int)(fabsf(a1 - a0) * sqrtf(r * s) * 1.6f) + 2, 3, 96); for (int i = 0; i <= n; i++) { float a = a0 + (a1 - a0) * i / n; line(cx + r * cosf(a), cy + r * sinf(a)); } }
    void fill(const Paint& p) {
        if (path.n < 2) return;
        float mx = 1e9f, my = 1e9f, Mx = -1e9f, My = -1e9f;
        for (int i = 0; i < path.n; i++) { mx = tmin(mx, path[i].x); Mx = tmax(Mx, path[i].x); my = tmin(my, path[i].y); My = tmax(My, path[i].y); }
        int x0 = tmax(cx0, (int)floorf(mx)), x1 = tmin(cx1, (int)ceilf(Mx) + 1), y0 = tmax(cy0, (int)floorf(my)), y1 = tmin(cy1, (int)ceilf(My) + 1);
        if (x0 >= x1 || y0 >= y1) return;
        int W = x1 - x0 + 2, H = y1 - y0; acc.resize(W * H); if (acc.n < W * H) return; memset(acc.d, 0, sizeof(float) * (size_t)(W * H));
        for (int k = 0; k < subs.n; k++) { int a = subs[k], b = k + 1 < subs.n ? subs[k + 1] : path.n; for (int i = a; i < b; i++) edge(path[i], path[i + 1 < b ? i + 1 : a], x0, y0, W, H); }
        float gx = p.x1 - p.x0, gy = p.y1 - p.y0, gl = gx * gx + gy * gy; gl = gl > 0 ? 1 / gl : 0;
        for (int y = 0; y < H; y++) {
            float c = 0; const float* A = acc.d + y * W; Col* d = px + (y0 + y) * stride + x0;
            unsigned pa = p.a >> 24;
            for (int x = 0; x < W - 2; x++) {
                c += A[x]; float v = fabsf(c); if (v < .004f) continue; if (v > 1) v = 1;
                Col col = p.a; unsigned al = pa;
                if (p.grad) { float t = (((x0 + x + .5f) / s - p.x0) * gx + ((y0 + y + .5f) / s - p.y0) * gy) * gl; col = mixc(p.a, p.b, t); al = col >> 24; }
                unsigned a = (unsigned)(v * al + .5f);
                if (a >= 255) d[x] = col | 0xFF000000u; else if (a) d[x] = over(d[x], col, a);
            }
        }
    }
    void edge(Pt a, Pt b, int ox, int oy, int W, int H) { // 符号付き面積の累積
        if (a.y == b.y) return; float dir = 1; if (a.y > b.y) { Pt t = a; a = b; b = t; dir = -1; }
        a.x -= ox; b.x -= ox; a.y -= oy; b.y -= oy; float dxdy = (b.x - a.x) / (b.y - a.y), x = a.x; if (a.y < 0) { x -= a.y * dxdy; a.y = 0; }
        int ye = tmin(H, (int)ceilf(b.y));
        for (int y = (int)a.y; y < ye; y++) {
            float* L = acc.d + y * W; float dy = tmin((float)(y + 1), b.y) - tmax((float)y, a.y); if (dy <= 0) continue;
            float xn = x + dxdy * dy, d = dy * dir, xa = tmin(x, xn), xb = tmax(x, xn); x = xn;
            float lim = (float)(W - 2); xa = clampv(xa, 0.f, lim); xb = clampv(xb, 0.f, lim);
            float f0 = floorf(xa); int i0 = (int)f0; float x1c = ceilf(xb); int i1 = (int)x1c;
            if (i1 <= i0 + 1) { float m = .5f * (xa + xb) - f0; L[i0] += d - d * m; L[i0 + 1] += d * m; }
            else { float q = 1 / (xb - xa), xf = xa - f0, a0 = .5f * q * (1 - xf) * (1 - xf), x1f = xb - x1c + 1, am = .5f * q * x1f * x1f;
                L[i0] += d * a0;
                if (i1 == i0 + 2) L[i0 + 1] += d * (1 - a0 - am);
                else { float a1 = q * (1.5f - xf); L[i0 + 1] += d * (a1 - a0); for (int i = i0 + 2; i < i1 - 1; i++) L[i] += d * q; float a2 = a1 + (i1 - i0 - 3) * q; L[i1 - 1] += d * (1 - a2 - am); }
                L[i1] += d * am; }
        }
    }
    // ---- 図形 ----
    void rect(float x, float y, float W, float H, const Paint& p) { reset(); move(x, y); line(x + W, y); line(x + W, y + H); line(x, y + H); fill(p); }
    void rrPath(float x, float y, float W, float H, float r) { r = tmin(r, tmin(W, H) * .5f); subs.push(path.n); float q = kPi / 2; arcTo(x + W - r, y + r, r, -q, 0); arcTo(x + W - r, y + H - r, r, 0, q); arcTo(x + r, y + H - r, r, q, 2 * q); arcTo(x + r, y + r, r, 2 * q, 3 * q); }
    void rrect(float x, float y, float W, float H, float r, const Paint& p) { reset(); rrPath(x, y, W, H, r); fill(p); }
    void frame(float x, float y, float W, float H, float r, float t, Col c) { reset(); rrPath(x, y, W, H, r); int k = path.n; rrPath(x + t, y + t, W - 2 * t, H - 2 * t, tmax(0.f, r - t)); for (int i = k, j = path.n - 1; i < j; i++, j--) { Pt q = path[i]; path[i] = path[j]; path[j] = q; } fill(solid(c)); }
    void circle(float x, float y, float r, const Paint& p) { reset(); subs.push(0); arcTo(x, y, r, 0, 2 * kPi); fill(p); }
    void arc(float x, float y, float r, float t, float a0, float a1, Col c) { if (a1 - a0 < .01f) return; reset(); subs.push(0); arcTo(x, y, r + t / 2, a0, a1); arcTo(x, y, r - t / 2, a1, a0); fill(solid(c)); }
    void seg(float x0, float y0, float x1, float y1, float t, Col c) { float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy); if (l < 1e-4f) return; dx *= t / 2 / l; dy *= t / 2 / l; reset(); move(x0 - dy, y0 + dx); line(x0 + dy, y0 - dx); line(x1 + dy, y1 - dx); line(x1 - dy, y1 + dx); fill(solid(c)); }
    void ribbon(const Pt* p, int n, float t, const Paint& c) { reset(); for (int i = 0; i < n; i++) { float yy = p[i].y - t / 2; if (!i) move(p[i].x, yy); else line(p[i].x, yy); } for (int i = n - 1; i >= 0; i--) line(p[i].x, p[i].y + t / 2); fill(c); }
    void tri(float x0, float y0, float x1, float y1, float x2, float y2, Col c) { reset(); move(x0, y0); line(x1, y1); line(x2, y2); fill(solid(c)); }
    void blit(const Canvas& o, float x, float y) { int X = (int)(x * s + .5f), Y = (int)(y * s + .5f); for (int j = 0; j < o.h; j++) { int yy = Y + j; if (yy < cy0 || yy >= cy1) continue; int a = tmax(0, cx0 - X), b = tmin(o.w, cx1 - X); if (b > a) memcpy(px + yy * stride + X + a, o.px + j * o.stride + a, sizeof(Col) * (size_t)(b - a)); } }
};

// ---- 文字 ----
struct Glyph { unsigned key; short w, h, ox, oy; float adv; unsigned char* bm; };
struct Fonts {
    stbtt_fontinfo f[2]; bool ok[2] = {false, false}; enum { N = 2048 }; Glyph g[N]; int used = 0;
    void init() { memset(g, 0, sizeof g); ok[0] = font_body_len > 100 && stbtt_InitFont(&f[0], font_body, 0); ok[1] = font_head_len > 100 && stbtt_InitFont(&f[1], font_head, 0); }
    void flush() { for (int i = 0; i < N; i++) { free(g[i].bm); } memset(g, 0, sizeof g); used = 0; }
    static int next(const char*& s) { const unsigned char* p = (const unsigned char*)s; int c = *p; if (!c) return 0; int n = 0; if (c >= 0xF0) { c &= 7; n = 3; } else if (c >= 0xE0) { c &= 15; n = 2; } else if (c >= 0xC0) { c &= 31; n = 1; } p++; while (n-- && (*p & 0xC0) == 0x80) c = c << 6 | (*p++ & 63); s = (const char*)p; return c; }
    const Glyph* get(int font, int cp, float px) {
        if (!ok[font]) return nullptr; int q = (int)(px * 2 + .5f); unsigned key = (unsigned)(cp << 11) ^ (unsigned)(q << 1) ^ (unsigned)font; if (!key) key = 1;
        unsigned i = (key * 2654435761u) >> 21; while (g[i].key && g[i].key != key) i = (i + 1) % N; if (g[i].key) return &g[i];
        if (used > N * 3 / 4) { flush(); i = (key * 2654435761u) >> 21; }
        used++; Glyph& G = g[i]; G.key = key; float sc = stbtt_ScaleForMappingEmToPixels(&f[font], q / 2.f); int id = stbtt_FindGlyphIndex(&f[font], cp); if (!id && cp > 32) id = stbtt_FindGlyphIndex(&f[font], 0x25A1);
        int a, l, w = 0, h = 0, ox = 0, oy = 0; stbtt_GetGlyphHMetrics(&f[font], id, &a, &l); unsigned char* b = stbtt_GetGlyphBitmap(&f[font], sc, sc, id, &w, &h, &ox, &oy); G.adv = a * sc; G.w = (short)(b ? w : 0); G.h = (short)(b ? h : 0); G.ox = (short)ox; G.oy = (short)oy; G.bm = b; return &G; }
    float width(const char* s, float size, float sc, int font = 0) { float x = 0; int c; while ((c = next(s))) { const Glyph* q = get(font, c, size * sc); if (q) x += q->adv; } return x / sc; }
    // y は文字の中心。align: 0 左 1 中央 2 右。maxw を超えたら「…」
    float draw(Canvas& cv, const char* s, float x, float y, float size, Col col, int align = 0, int font = 0, float maxw = 0) {
        float W = width(s, size, cv.s, font); bool cut = maxw > 0 && W > maxw; float lim = maxw - (cut ? size : 0);
        if (cut) W = maxw; if (align == 1) x -= W / 2; else if (align == 2) x -= W;
        float X = floorf(x * cv.s + .5f), X0 = X; int base = (int)floorf((y + size * .37f) * cv.s + .5f); int c;
        while ((c = next(s))) { if (cut && (X - X0) / cv.s > lim - size * .6f) { s = ""; c = 0x2026; cut = false; } const Glyph* q = get(font, c, size * cv.s); if (!q) break; put(cv, *q, (int)(X + .5f), base, col); X += q->adv; }
        return (X - X0) / cv.s; }
    static void put(Canvas& cv, const Glyph& q, int x, int y, Col col) { unsigned ca = col >> 24; x += q.ox; y += q.oy;
        for (int j = 0; j < q.h; j++) { int yy = y + j; if (yy < cv.cy0 || yy >= cv.cy1) continue; Col* d = cv.px + yy * cv.stride; const unsigned char* b = q.bm + j * q.w; for (int i = 0; i < q.w; i++) { int xx = x + i; if (!b[i] || xx < cv.cx0 || xx >= cv.cx1) continue; unsigned a = (b[i] * ca + 127) / 255; d[xx] = a >= 255 ? (col | 0xFF000000u) : Canvas::over(d[xx], col, a); } } }
};
} // namespace st

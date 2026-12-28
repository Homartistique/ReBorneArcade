// Dessin lisse : formes, textes et icones, dans une image BGRA premultipliee. Rien de Windows ici.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "lib/stb_truetype.h"
#pragma GCC diagnostic pop
#include "lib/inter.h"

inline float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline float smooth(float t) { t = clamp01(t); return t * t * (3 - 2 * t); }
inline float easeOut(float t) { t = 1 - clamp01(t); return 1 - t * t * t; }
inline float easeInOut(float t) { t = clamp01(t); return t < .5f ? 4 * t * t * t : 1 - (2 - 2 * t) * (2 - 2 * t) * (2 - 2 * t) / 2; }
// Valeur qui rejoint sa cible en douceur ; bounce : leger rebond.
struct Spring {
  float v = 0, to = 0, speed = 0;
  void step(float dt, float stiff = 260, float damp = 28) { for (int i = 0; i < 4; i++) { speed += ((to - v) * stiff - speed * damp) * dt / 4; v += speed * dt / 4; } if (std::fabs(to - v) < .0008f && std::fabs(speed) < .01f) { v = to; speed = 0; } }
  bool still() const { return v == to && speed == 0; }
};

struct Font {
  stbtt_fontinfo f; float up = 0;
  struct Glyph { int w = 0, h = 0, x = 0, y = 0; float adv = 0; std::vector<uint8_t> a; };
  std::map<uint64_t, Glyph> cache;
  explicit Font(const unsigned char* d) { stbtt_InitFont(&f, d, 0); }
  const Glyph& glyph(int c, float size, int sub) {
    uint64_t key = (uint64_t)c << 32 | (uint32_t)std::lround(size * 16) << 2 | sub; auto it = cache.find(key); if (it != cache.end()) return it->second;
    Glyph g; float k = stbtt_ScaleForMappingEmToPixels(&f, size); int adv, lsb; stbtt_GetCodepointHMetrics(&f, c, &adv, &lsb); g.adv = adv * k;
    if (uint8_t* p = stbtt_GetCodepointBitmapSubpixel(&f, k, k, sub / 4.f, 0, c, &g.w, &g.h, &g.x, &g.y)) { g.a.assign(p, p + (size_t)g.w * g.h); stbtt_FreeBitmap(p, 0); }
    if (cache.size() > 1500) cache.clear();
    return cache[key] = g;
  }
  float width(const std::wstring& s, float size) { float x = 0, k = stbtt_ScaleForMappingEmToPixels(&f, size); for (size_t i = 0; i < s.size(); i++) { x += glyph(s[i], size, 0).adv; if (i + 1 < s.size()) x += k * stbtt_GetCodepointKernAdvance(&f, s[i], s[i + 1]); } return x; }
};
inline Font& medium() { static Font f(InterMedium); return f; }
inline Font& bold() { static Font f(InterSemiBold); return f; }

struct Canvas {
  uint32_t* p = nullptr; int w = 0, h = 0, cx0 = 0, cy0 = 0, cx1 = 1 << 20, cy1 = 1 << 20; // cx, cy : zone ou l'on a le droit de dessiner
  void clip(float x, float y, float W, float H) { cx0 = (int)x; cy0 = (int)y; cx1 = (int)(x + W); cy1 = (int)(y + H); }
  void unclip() { cx0 = cy0 = 0; cx1 = cy1 = 1 << 20; }
  static uint32_t over(uint32_t d, uint32_t rgb, float a) { // a : 0..1
    uint32_t A = (uint32_t)(a * 256 + .5f), B = 256 - A, s = 0xFF000000 | rgb;
    return ((((d & 0xFF00FF) * B + (s & 0xFF00FF) * A) >> 8) & 0xFF00FF) | (((d >> 8 & 0xFF00FF) * B + (s >> 8 & 0xFF00FF) * A) & 0xFF00FF00);
  }
  void dot(int x, int y, uint32_t rgb, float a) { if (a > .002f && x >= cx0 && y >= cy0 && x < std::min(w, cx1) && y < std::min(h, cy1) && x >= 0 && y >= 0) { uint32_t& o = p[(size_t)y * w + x]; o = over(o, rgb, a > 1 ? 1 : a); } }
  static float cover(float d) { return clamp01(.5f - d); }
  static float box(float x, float y, float hw, float hh, float r, float n = 2) {
    float qx = std::fabs(x) - hw + r, qy = std::fabs(y) - hh + r;
    if (qx <= 0 || qy <= 0) return std::max(qx, qy) - r;
    if (n <= 2.01f) return std::sqrt(qx * qx + qy * qy) - r;
    float m = std::max(qx, qy), a = qx / m, b = qy / m, an = std::pow(a, n - 1), bn = std::pow(b, n - 1);
    float sum = a * an + b * bn, sn = std::pow(sum, 1 / n), l = m * sn, grad = sn / sum * std::sqrt(an * an + bn * bn);
    float div = r > 0 ? 1 + (grad - 1) * std::min(1.f, l / (.5f * r)) : grad;
    return (l - r) / div;
  }
  // Rectangle arrondi ; stroke > 0 : seulement le contour, vers l'interieur ; n > 2 : coin continu (« squircle »).
  void round(float x, float y, float W, float H, float r, uint32_t rgb, float a, float stroke = 0, float n = 2) {
    r = std::min(r, std::min(W, H) / 2); float cx = x + W / 2, cy = y + H / 2; int x0 = std::max(0, (int)x - 1), x1 = std::min(w, (int)(x + W) + 2), y0 = std::max(0, (int)y - 1), y1 = std::min(h, (int)(y + H) + 2);
    for (int j = y0; j < y1; j++) {
      // Loin des bords, la distance ne depend pas de x : un seul calcul par ligne.
      const float v = j + .5f - cy, flat = std::fabs(v) <= H / 2 - r ? W / 2 - 1.5f - stroke : W / 2 - r - 1; int a0 = (int)std::ceil(cx - flat), a1 = (int)std::floor(cx + flat); const bool wide = flat > 0 && a1 - a0 > 8;
      if (wide) { float d = box(0, v, W / 2, H / 2, r, n), c = std::fabs(v) <= H / 2 - r && !stroke ? std::min(1.f, cover(d)) : cover(d); if (stroke > 0) c -= cover(d + stroke); if (c * a > .002f && j >= std::max(0, cy0) && j < std::min(h, cy1)) { float k = std::min(1.f, c * a); uint32_t* o = p + (size_t)j * w; for (int i = std::max(std::max(a0, 0), cx0), e = std::min(std::min(a1, w), cx1); i < e; i++) o[i] = over(o[i], rgb, k); } }
      for (int i = x0; i < x1; i++) {
      if (wide && i >= a0 && i < a1) { i = a1; if (i >= x1) break; }
      float d = box(i + .5f - cx, j + .5f - cy, W / 2, H / 2, r, n), c = cover(d); if (stroke > 0) c -= cover(d + stroke); if (c > 0) dot(i, j, rgb, c * a);
      }
    }
  }
  void line(float ax, float ay, float bx, float by, float t, uint32_t rgb, float a) {
    float ux = bx - ax, uy = by - ay, n = std::max(1e-6f, ux * ux + uy * uy); int x0 = (int)(std::min(ax, bx) - t) - 1, x1 = (int)(std::max(ax, bx) + t) + 2, y0 = (int)(std::min(ay, by) - t) - 1, y1 = (int)(std::max(ay, by) + t) + 2;
    for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) { float x = i + .5f - ax, y = j + .5f - ay, k = clamp01((x * ux + y * uy) / n); float dx = x - ux * k, dy = y - uy * k; float c = cover(std::sqrt(dx * dx + dy * dy) - t / 2); if (c > 0) dot(i, j, rgb, c * a); }
  }
  template <class F> void shape(float cx, float cy, float R, uint32_t rgb, float a, F dist) { for (int j = (int)(cy - R) - 1; j <= (int)(cy + R) + 1; j++) for (int i = (int)(cx - R) - 1; i <= (int)(cx + R) + 1; i++) { float c = cover(dist(i + .5f - cx, j + .5f - cy)); if (c > 0) dot(i, j, rgb, c * a); } }
  // align : 0 gauche, 1 centre, 2 droite ; y : ligne de base.
  float text(Font& f, float size, const std::wstring& s, float x, float y, uint32_t rgb, float a = 1, int align = 0) {
    float W = f.width(s, size), k = stbtt_ScaleForMappingEmToPixels(&f.f, size); if (align) x -= align == 1 ? W / 2 : W; int by = (int)std::lround(y);
    for (size_t i = 0; i < s.size(); i++) {
      float q = std::floor(x * 4 + .5f) / 4; int ix = (int)std::floor(q), sub = (int)((q - ix) * 4) & 3; const Font::Glyph& g = f.glyph(s[i], size, sub);
      for (int v = 0; v < g.h; v++) for (int u = 0; u < g.w; u++) if (uint8_t c = g.a[(size_t)v * g.w + u]) dot(ix + g.x + u, by + g.y + v, rgb, c / 255.f * a);
      x += g.adv; if (i + 1 < s.size()) x += k * stbtt_GetCodepointKernAdvance(&f.f, s[i], s[i + 1]);
    }
    return W;
  }
};

// Icones fines, dans l'esprit de celles du Mac. s : taille d'un pixel logique.
namespace Icon {
  enum Id { GEAR, EXPAND, SHRINK, MINUS, CROSS, SUN, MOON, AUTO, NOTE, SPEAKER, SPACE, ECHO, SWAP, PREV, NEXT, DROP, WAND };
  // Les boutons du haut, en gros points comme les dessins de la borne. Chaque point tombe juste sur l'ecran, pour rester net.
  inline void pixels(Canvas& c, Id id, float x, float y, float s, uint32_t rgb, float a) {
    static const char *const gear[] = {"...###...", ".#.###.#.", ".#######.", "###...###", "###...###", "###...###", ".#######.", ".#.###.#.", "...###..."},
      *const expand[] = {".....####", "......###", ".....####", "....##..#", "........." , "#..##....", "####.....", "###......", "####....."},
      *const shrink[] = {".....#..#", ".....#.##", ".....###.", ".....####", ".........", "####.....", ".###.....", "##.#.....", "#..#....."},
      *const minus[] = {"########", "########"}, *const cross[] = {"##....##", "###..###", ".######.", "..####..", "..####..", ".######.", "###..###", "##....##"};
    const char* const* rows; int n; auto take = [&](auto& r) { rows = r; n = (int)std::size(r); };
    switch (id) { case GEAR: take(gear); break; case EXPAND: take(expand); break; case SHRINK: take(shrink); break; case MINUS: take(minus); break; case CROSS: take(cross); break; default: return; }
    const int d = std::max(1, (int)std::lround(2 * s)), wide = (int)strlen(rows[0]), x0 = (int)std::lround(x - wide * d / 2.f), y0 = (int)std::lround(y - n * d / 2.f);
    for (int j = 0; j < n * d; j++) for (int i = 0; i < wide * d; i++) { const int X = x0 + i, Y = y0 + j; if (rows[j / d][i / d] != '#' || X < 0 || Y < 0 || X >= c.w || Y >= c.h) continue; uint32_t& o = c.p[(size_t)Y * c.w + X]; o = Canvas::over(o, rgb, a); }
  }
  inline void draw(Canvas& c, Id id, float x, float y, float s, uint32_t rgb, float a) {
    const float t = 1.55f * s; auto L = [&](float ax, float ay, float bx, float by, float k = 1) { c.line(x + ax * s, y + ay * s, x + bx * s, y + by * s, t, rgb, a * k); };
    auto ring = [&](float ox, float oy, float r, float from = -4, float to = 4, float k = 1) { c.shape(x + ox * s, y + oy * s, (r + 2) * s, rgb, a * k, [&](float u, float v) { float d = std::fabs(std::sqrt(u * u + v * v) - r * s) - t / 2; if (from > -4) { float g = std::atan2(v, u); if (g < from || g > to) { float e = g < from ? from : to; d = std::hypot(u - r * s * std::cos(e), v - r * s * std::sin(e)) - t / 2; float e2 = g < from ? to : from; d = std::min(d, (float)std::hypot(u - r * s * std::cos(e2), v - r * s * std::sin(e2)) - t / 2); } } return d; }); };
    auto disc = [&](float ox, float oy, float r) { c.shape(x + ox * s, y + oy * s, r * s, rgb, a, [&](float u, float v) { return std::sqrt(u * u + v * v) - r * s; }); };
    auto speaker = [&](float ox) { c.shape(x + ox * s, y, 7 * s, rgb, a, [&](float u, float v) { u /= s; v = std::fabs(v) / s; float body = std::max(std::max(-4.6f - u, u), v - 2.3f), cone = std::max(std::max(-1.8f - u, u - 2.6f), (v - 2.3f - (u + 1.8f) * .82f) * .77f); return (std::min(body, cone) - .35f) * s; }); };
    switch (id) {
      case GEAR:
        c.shape(x, y, 10 * s, rgb, a, [&](float u, float v) { float r = std::hypot(u, v) / s, g = std::cos(std::atan2(v, u) * 8), k = clamp01(g * 1.35f + .5f); k = k * k * (3 - 2 * k); return (std::fabs(r - (6.25f + 1.75f * k)) - .72f) * s; });
        ring(0, 0, 2.7f); break;
      case EXPAND: L(1.6f, -1.6f, 6, -6); L(6, -6, 1.8f, -6); L(6, -6, 6, -1.8f); L(-1.6f, 1.6f, -6, 6); L(-6, 6, -1.8f, 6); L(-6, 6, -6, 1.8f); break;
      case SHRINK: L(1.6f, -1.6f, 6.2f, -6.2f); L(1.6f, -1.6f, 5.8f, -1.6f); L(1.6f, -1.6f, 1.6f, -5.8f); L(-1.6f, 1.6f, -6.2f, 6.2f); L(-1.6f, 1.6f, -5.8f, 1.6f); L(-1.6f, 1.6f, -1.6f, 5.8f); break;
      case MINUS: L(-5.6f, 0, 5.6f, 0); break;
      case CROSS: L(-4.8f, -4.8f, 4.8f, 4.8f); L(-4.8f, 4.8f, 4.8f, -4.8f); break;
      case SUN: disc(0, 0, 3.5f); for (int i = 0; i < 8; i++) { float g = i * .785398f, u = std::cos(g), v = std::sin(g); L(u * 6.1f, v * 6.1f, u * 7.8f, v * 7.8f); } break;
      case MOON: c.shape(x, y, 9 * s, rgb, a, [&](float u, float v) { return std::max((float)std::hypot(u, v) - 7.4f * s, 6.6f * s - (float)std::hypot(u - 3.9f * s, v + 3.1f * s)); }); break;
      case AUTO: ring(0, 0, 6.8f); c.shape(x, y, 8 * s, rgb, a, [&](float u, float v) { return std::max((float)std::hypot(u, v) - 6.8f * s, -u); }); break;
      case NOTE: L(-2.6f, 5, -2.6f, -5); L(-2.6f, -5, 5, -6.6f); L(5, -6.6f, 5, 3.2f); L(-2.6f, -2.8f, 5, -4.4f); disc(-4.5f, 5, 2.3f); disc(3.1f, 3.4f, 2.3f); break;
      case SPEAKER: speaker(-3); ring(-1, 0, 4.4f, -.8f, .8f); ring(-1, 0, 7.6f, -.85f, .85f); break;
      case SPACE: disc(0, 0, 2.7f); ring(0, 0, 6.8f, -2.75f, -.4f); ring(0, 0, 6.8f, .4f, 2.75f); disc(6.8f, 0, 1.35f); disc(-6.8f, 0, 1.35f); break;
      case ECHO: disc(-5, 0, 2.5f); ring(-5, 0, 5.4f, -.95f, .95f); ring(-5, 0, 8.8f, -.8f, .8f, .72f); ring(-5, 0, 12.2f, -.68f, .68f, .42f); break;
      case DROP: L(0, -8, -4.2f, -1.2f); L(0, -8, 4.2f, -1.2f); c.shape(x, y + 1.8f * s, 7 * s, rgb, a, [&](float u, float v) { float d = std::fabs(std::sqrt(u * u + v * v) - 5 * s) - t / 2; return std::max(d, -v - 3 * s); }); break;
      case WAND: L(-6.5f, 6.5f, 1.5f, -1.5f); L(4.5f, -7.5f, 4.5f, -4); L(8, -4.5f, 4.8f, -4.5f, .9f); L(-2.5f, -7, -2.5f, -4.5f, .7f); L(-3.8f, -5.7f, -1.2f, -5.7f, .7f); L(6.5f, 1, 6.5f, 3.6f, .7f); L(5.2f, 2.3f, 7.8f, 2.3f, .7f); break;
      case PREV: L(1.8f, -3.8f, -2, 0); L(-2, 0, 1.8f, 3.8f); break;
      case NEXT: L(-1.8f, -3.8f, 2, 0); L(2, 0, -1.8f, 3.8f); break;
      case SWAP: L(-6, -3, 6, -3); L(6, -3, 3, -6); L(6, 3, -6, 3); L(-6, 3, -3, 6); break;
    }
  }
}

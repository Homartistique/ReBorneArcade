// Verre : une image floutee, voilee (sombre ou claire, plus ou moins opaque), et deviee pres des bords comme par une lentille.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "parallel.h"

struct Glass {
  static constexpr float SQUIRCLE = 3.4f;
  int w = 0, h = 0; float s = 1, radius = 0, curve = SQUIRCLE, bevel = 22, bend = 36;
  float veil = .5f, day = 0, clean = 0, shade = 0;        // clean : part de l'image nette sous le verre
                   // opacite du voile (0 transparent, 1 opaque) ; 0 nuit, 1 jour
  std::vector<uint32_t> out;                  // BGRA premultiplie, w x h
  // Distance signee au bord arrondi (positive dedans) et direction vers l'exterieur. n = 2 : cercle, > 2 : superellipse (« squircle »).
  static float edge(float x, float y, float w, float h, float r, float& nx, float& ny, float n = SQUIRCLE) {
    float px = x - w / 2, py = y - h / 2, qx = std::fabs(px) - w / 2 + r, qy = std::fabs(py) - h / 2 + r; float sx = px < 0 ? -1.f : 1.f, sy = py < 0 ? -1.f : 1.f;
    if (qx > 0 && qy > 0) {
      if (n <= 2.01f) { float l = std::sqrt(qx * qx + qy * qy); nx = sx * qx / l; ny = sy * qy / l; return r - l; }
      float m = std::max(qx, qy), a = qx / m, b = qy / m, an = std::pow(a, n - 1), bn = std::pow(b, n - 1);
      float sum = a * an + b * bn, sn = std::pow(sum, 1 / n), l = m * sn, gl = std::sqrt(an * an + bn * bn);
      nx = sx * an / gl; ny = sy * bn / gl;
      float grad = sn / sum * gl, div = r > 0 ? 1 + (grad - 1) * std::min(1.f, l / (.5f * r)) : grad;
      return (r - l) / div;
    }
    if (qx > qy) { nx = sx; ny = 0; return r - qx; } nx = 0; ny = sy; return r - qy;
  }
  static int glow(float d, float nx, float ny, float t, float s) {   // reflet doux du bord, un peu plus eclaire en haut a gauche
    float dir = -(nx * .6f + ny * .8f), lit = dir > 0 ? dir * dir : dir * dir * .25f;
    float u = std::max(0.f, 1 - std::fabs(d - 1.05f * s) / (2.3f * s)), line = u * u * (3 - 2 * u);
    return (int)(line * (13 + 46 * lit) + t * t * t * (2 + 10 * lit));
  }
  void prepare(int W, int H, float scale, float r) {
    if (W == w && H == h && scale == s && r == radius && curve == curve0) return;
    w = W; h = H; s = scale; radius = r; curve0 = curve; out.assign((size_t)w * h, 0); px.assign((size_t)w * h, P{0, 0, 255, 0, 0}); if (r <= 0) return;
    const float b = std::min(bevel * s, r), m = std::max(std::max(b, r), 5 * s);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
      if (x == (int)m + 2 && y > m + 1 && y < h - m - 2) x = std::max(x, w - (int)m - 3);
      P& p = px[(size_t)y * w + x]; float nx, ny, d = edge(x + .5f, y + .5f, (float)w, (float)h, r, nx, ny, curve); p.a = (uint8_t)(255 * std::min(1.f, std::max(0.f, d + .5f)));
      float t = b > 0 ? std::min(1.f, std::max(0.f, 1 - d / b)) : 0, push = -(1 - std::sqrt(1 - t * t)) * bend * s;
      p.dx = (int16_t)(nx * push * 16); p.dy = (int16_t)(ny * push * 16); p.sharp = (uint8_t)(255 * std::min(1.f, t * 1.5f)); p.rim = (uint8_t)glow(d, nx, ny, t, s);
    }
  }
  // Image a mettre derriere le verre. fog : force du flou.
  void source(const uint32_t* src, int W, int H, float scale, float fog = 3.2f, float sharpness = 0) {
    sw = W; sh = H; clean = sharpness; if (clean >= 1) whole.assign(src, src + (size_t)W * H); else { whole.clear(); whole.shrink_to_fit(); } shrink(src, W, H, half, hw, hh); shrink(half.data(), hw, hh, soft, qw, qh); int r = std::max(1, (int)std::lround(fog * scale)); for (int i = 0; i < 3; i++) blur(soft, qw, qh, r);
  }
  // Fond uni du verre, voile compris. Selon clean, l'image reste floue, un peu nette, ou entierement nette.
  void dress() {
    setup(); clear = (int)(256 * std::min(1.f, clean)); if (clean >= 1) { body.resize(whole.size()); bw = sw; bh = sh; step = 1; for (size_t i = 0; i < whole.size(); i++) body[i] = tone(whole[i], 0, 0); return; }
    if (!clear) { body.resize(soft.size()); for (size_t i = 0; i < soft.size(); i++) body[i] = tone(soft[i], 0, 0); bw = qw; bh = qh; step = 4; return; }
    body.resize(half.size()); bw = hw; bh = hh; step = 2; for (int y = 0; y < hh; y++) for (int x = 0; x < hw; x++) { uint32_t& o = body[(size_t)y * hw + x]; o = tone(lerp(mix(soft, qw, qh, x * 128 - 64, y * 128 - 64), half[(size_t)y * hw + x], clear), 0, 0); }
  }
  // Une ligne du fond, de n points a partir de x,y.
  void row(int x, int y, int n, uint32_t* o) {
    int Y = std::min((bh - 1) * 256, std::max(0, (y * 256 + 128) / step - 128)), a = Y >> 8, b = std::min(bh - 1, a + 1); static thread_local std::vector<uint32_t> line_; line_.resize(bw + 1); const uint32_t *p = &body[(size_t)a * bw], *q = &body[(size_t)b * bw]; uint32_t v = Y & 255;
    for (int i = 0; i < bw; i++) line_[i] = lerp(p[i], q[i], v); line_[bw] = line_[bw - 1];
    int X = (x * 256 + 128) / step - 128, dx = 256 / step, top = (bw - 1) * 256; for (int i = 0; i < n; i++, X += dx) { int k = X < 0 ? 0 : X > top ? top : X; o[i] = 0xFF000000 | lerp(line_[k >> 8], line_[(k >> 8) + 1], k & 255); }
  }
  // ox, oy : place du verre dans l'image source.
  void render(int ox = 0, int oy = 0) {
    dress();
    spread(h, 32, [&](int from, int to) { for (int y = from; y < to; y++) {
      const P* p = &px[(size_t)y * w]; uint32_t* o = &out[(size_t)y * w]; row(ox, oy + y, w, o);
      for (int x = 0; x < w; x++, p++) if (p->sharp | p->rim | (p->a ^ 255)) {
        int X = (x + ox) * 16 + p->dx, Y = (y + oy) * 16 + p->dy; uint32_t e = mix(half, hw, hh, X * 8 - 64, Y * 8 - 64), c = lerp(mix(soft, qw, qh, X * 4 - 96, Y * 4 - 96), e, clear);
        uint32_t v = 0xFF000000 | tone(c, 0, p->rim); o[x] = p->a == 255 ? v : mul(v, p->a);
      }
    } });
  }
  // Sans image derriere : un simple voile, laisse passer par Windows.
  void plain() {
    setup(); int a = std::max(40, (int)(255 * base)); for (size_t i = 0; i < px.size(); i++) { int g = px[i].rim; uint32_t v = (uint32_t)std::min(255, a + g) << 24; for (int k = 0; k < 3; k++) v |= (uint32_t)std::min(255, (int)(tint[k] - shade * day * (k ? 34 : 26)) * a / 255 + g) << 8 * k; out[i] = mul(v, px[i].a); }
  }
  static uint32_t mul(uint32_t v, int a) { uint32_t o = 0; for (int i = 0; i < 32; i += 8) o |= ((v >> i & 255) * a / 255) << i; return o; }
  static uint32_t lerp(uint32_t p, uint32_t q, uint32_t u) { uint32_t v = 256 - u; return ((((p & 0xFF00FF) * v + (q & 0xFF00FF) * u) >> 8) & 0xFF00FF) | ((((p >> 8 & 0xFF) * v + (q >> 8 & 0xFF) * u) >> 8) << 8); }
  // Reglage de flou de 0 (net) a 1 : rayon et part d'image nette.
  static float fogOf(float blur) { return 3.2f * std::pow(std::max(.12f, blur) / .5f, 1.7f); }
  static float cleanOf(float blur) { return blur < .015f ? 1.f : std::max(0.f, .9f * (1 - blur / .3f)); }
  // Ce qu'il y a derriere : luminosite moyenne et agitation (contrastes, details), de 0 a 1.
  void study(float& mean, float& busy) const {
    double a = 0, b = 0, d = 0; int n = 0; auto lum = [&](uint32_t c) { return ((c & 255) * 29 + (c >> 8 & 255) * 150 + (c >> 16 & 255) * 77) / 65280.; };
    for (int y = 2; y + 2 < hh; y += 5) for (int x = 2; x + 2 < hw; x += 5) { double v = lum(half[(size_t)y * hw + x]); a += v; b += v * v; d += std::fabs(v - lum(half[(size_t)y * hw + x + 2])) + std::fabs(v - lum(half[(size_t)(y + 2) * hw + x])); n++; }
    if (!n) return; mean = (float)(a / n); busy = (float)std::min(1., std::sqrt(std::max(0., b / n - a * a / n / n)) * 1.3 + d / n * 2.5);
  }
  bool sourced(int W, int H) const { return sw == W && sh == H; }

private:
  struct P { int16_t dx, dy; uint8_t a, rim, sharp; };
  std::vector<P> px; std::vector<uint32_t> whole, half, soft, body, tmp; int hw = 0, hh = 0, qw = 0, qh = 0, bw = 0, bh = 0, step = 4, sw = 0, sh = 0, clear = 0; float base = 0, curve0 = 0; int tint[3] = {}, A = 0, adapt = 0;
  void setup() { base = .10f + .90f * veil; A = (int)(256 * base); adapt = (int)(150 * std::min(1.f, veil * 2.4f)); const int n[3] = {15, 11, 11}, d[3] = {252, 248, 247}; for (int i = 0; i < 3; i++) tint[i] = (int)(n[i] + (d[i] - n[i]) * day); }
  // Le voile se renforce la ou l'image gene la lecture : zones claires la nuit, sombres le jour.
  uint32_t tone(uint32_t c, int sharp, int rim) const {
    int q[3] = {(int)(c & 255), (int)(c >> 8 & 255), (int)(c >> 16 & 255)}, l = (q[0] * 29 + q[1] * 150 + q[2] * 77) >> 8, bad = (int)(l + (255 - 2 * l) * day), a = A + (256 - A) * adapt / 256 * bad / 255; a -= a * sharp / 1100; uint32_t o = 0;
    for (int i = 0; i < 3; i++) { int v = l + (q[i] - l) * 21 / 16; v += (tint[i] - v) * a / 256 + rim; o |= (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v) << 8 * i; } return o;
  }
  static void shrink(const uint32_t* a, int w, int h, std::vector<uint32_t>& o, int& W, int& H) {
    W = std::max(1, w / 2); H = std::max(1, h / 2); o.resize((size_t)W * H);
    for (int y = 0; y < H; y++) {
      const uint32_t *p = a + (size_t)std::min(h - 1, y * 2) * w, *q = a + (size_t)std::min(h - 1, y * 2 + 1) * w; uint32_t* t = &o[(size_t)y * W];
      for (int x = 0; x < W; x++) { int i = std::min(w - 1, x * 2), j = std::min(w - 1, x * 2 + 1); uint32_t rb = (p[i] & 0xFF00FF) + (p[j] & 0xFF00FF) + (q[i] & 0xFF00FF) + (q[j] & 0xFF00FF), g = (p[i] >> 8 & 255) + (p[j] >> 8 & 255) + (q[i] >> 8 & 255) + (q[j] >> 8 & 255); t[x] = (rb >> 2 & 0xFF00FF) | (g >> 2) << 8; }
    }
  }
  static void line(const uint32_t* a, int step, int n, int r, uint32_t* o, int ostep) {
    uint32_t c[3] = {}, d = 65536 / (2 * r + 1); auto at = [&](int i) { return a[(size_t)std::min(n - 1, std::max(0, i)) * step]; };
    for (int i = -r; i <= r; i++) { uint32_t v = at(i); c[0] += v & 255; c[1] += v >> 8 & 255; c[2] += v >> 16 & 255; }
    for (int i = 0; i < n; i++) { o[(size_t)i * ostep] = (c[0] * d + 32768) >> 16 | ((c[1] * d + 32768) >> 16) << 8 | ((c[2] * d + 32768) >> 16) << 16; uint32_t p = at(i + r + 1), q = at(i - r); c[0] += (p & 255) - (q & 255); c[1] += (p >> 8 & 255) - (q >> 8 & 255); c[2] += (p >> 16 & 255) - (q >> 16 & 255); }
  }
  void blur(std::vector<uint32_t>& b, int w, int h, int r) { tmp.resize(b.size()); for (int y = 0; y < h; y++) line(&b[(size_t)y * w], 1, w, r, &tmp[(size_t)y * w], 1); for (int x = 0; x < w; x++) line(&tmp[x], w, h, r, &b[x], w); }
  static uint32_t mix(const std::vector<uint32_t>& b, int w, int h, int X, int Y) { // lecture lissee, position en 1/256 de point
    X = std::min((w - 1) * 256, std::max(0, X)); Y = std::min((h - 1) * 256, std::max(0, Y)); int x = X >> 8, y = Y >> 8, x1 = std::min(w - 1, x + 1); const uint32_t *p = &b[(size_t)y * w], *q = &b[(size_t)std::min(h - 1, y + 1) * w];
    return lerp(lerp(p[x], p[x1], X & 255), lerp(q[x], q[x1], X & 255), Y & 255);
  }
};

// Lumieres du neon : les evenements du jeu allument des sources, qui eclairent les murs, le verre et ses bords, puis s'eteignent en douceur.
// Les sprites ne changent pas. Tout se calcule sur une grille de cases de 2 x 2 points de la borne, agrandie en la lissant.
#pragma once
#include <algorithm>
#include <cmath>
#include <emmintrin.h>
#include <vector>
#include "game.h"
#include "ui.h"
#include "parallel.h"

struct Neon {
  int power = 1;                                        // 0 coupe, 1 doux, 2 fort
  uint32_t accent = 0x0A84FF;                           // couleur choisie dans Windows
  struct Light { float x, y, reach, speed, life, age, gain; uint32_t rgb; int kind; }; // en points de la borne ; kind : 0 halo, 1 anneau, 2 vague de bas en haut
  std::vector<Light> lights; struct Rim { float age, life, gain; uint32_t rgb; }; std::vector<Rim> rims;
  float charge = 0, dark = 0, spotX = 112, spotY = 144, white = 0;                      // super-pastille, mort, record

  static float X(int x) { return 240.f - x; } static float Y(int y) { return y + 16.f; } // position d'un personnage a l'ecran
  static bool wall(const namco_t* m, int c, int r) { return c >= 0 && c < 28 && r >= 2 && r < 34 && (m->video_ram[0x40 + (27 - c) * 32 + r - 2] & 0xC0) == 0xC0; }
  static uint32_t fruit(int level) { static const uint32_t v[13] = {0xFF3030, 0xFF4060, 0xFFA030, 0xFFA030, 0xFF3838, 0xFF3838, 0x40E070, 0x40E070, 0xFFE040, 0xFFE040, 0xFFE860, 0xFFE860, 0x50E8FF}; return v[std::min(12, std::max(0, level))]; }

  void ghost(float x, float y, int n) { float k = .62f + .2f * n; add({x, y, 46.f + 12 * n, 0, .75f, 0, k, 0x3A78FF, 0}); add({x, y, 9, 210.f + 30 * n, .8f, 0, k * .9f, 0x59A8FF, 1}); rims.push_back({0, .9f, .35f + .17f * n, 0x3A78FF}); }
  void eaten(float x, float y, uint32_t c) { add({x, y, 52, 0, .9f, 0, .8f, c, 0}); add({x, y, 10, 150, .8f, 0, .55f, c, 1}); rims.push_back({0, .8f, .35f, c}); }
  void cleared() { add({112, 290, 26, -330, 1.05f, 0, 1.f, 0x7FB8FF, 2}); rims.push_back({-.75f, 1.3f, 1.f, 0xBFDCFF}); }
  void clear() { lights.clear(); rims.clear(); charge = dark = 0; was = Was(); }

  // A chaque image du jeu : ce qui vient de changer dans la memoire de la borne.
  void watch(Game& g, float dt) {
    if (!power) { clear(); return; }
    auto& R = g; int st = R.ram(0x4E04), mode = R.ram(0x4E00), eat = R.ram(0x4DA4), fx = R.ram(0x4EBC), die = R.ram(0x4DA5), life = R.ram(0x4E9C) & 1, pop = g.duo.s.on ? g.duo.s.pop.left : 0; bool power_ = R.ram(0x4DA6) != 0 && st == 3 && mode == 3; float px = X(R.ram(0x4D09)), py = Y(R.ram(0x4D08)); since += dt;
    if (mode == 3) { // 4DA4 designe le fantome touche : bleu, il est mange ; sinon c'est lui qui attrape Pac-Man
      if (!g.duo.s.on && eat >= 1 && eat <= 4 && !was.eat && R.ram(0x4DA6 + eat) && !die) ghost(X(R.ram(0x4CFF + 2 * eat)), Y(R.ram(0x4CFE + 2 * eat)), std::min(3, std::max(0, R.ram(0x4DD0) - 1)));
      if (pop > was.pop && since > .25f) { since = 0; ghost(X(g.duo.s.pop.x), Y(g.duo.s.pop.y), std::min(3, std::max(0, (g.duo.s.pop.shape >> 2) - 0x28))); }
      if ((fx & 4) && !(was.fx & 4)) eaten(px, py, fruit(R.ram(0x4E13)));
      if (st >= 0x0C && st < 0x20 && was.st == 3) cleared();
      if (power_ && !was.power) { add({px, py, 10, 240, .9f, 0, .7f, accent, 1}); rims.push_back({0, .7f, .4f, accent}); }
      if (life && !was.life) { add({px, py, 60, 0, 1.2f, 0, .5f, 0xFFF0B0, 0}); rims.push_back({0, 1.2f, .4f, 0xFFF0B0}); }
    }
    float to = die ? std::min(1.f, die / 9.f) : 0; if (die && dark < .02f) { spotX = px; spotY = py; } dark += (to - dark) * std::min(1.f, dt * (die ? 4.f : 2.2f)); charge += ((power_ ? 1.f : 0.f) - charge) * std::min(1.f, dt * (power_ ? 5.f : 1.8f));
    if (std::fabs(to - dark) < .004f) dark = to; if (std::fabs((power_ ? 1.f : 0.f) - charge) < .004f) charge = power_;
    was = {eat, fx, st, life, pop, power_}; step(dt);
  }
  void step(float dt) {
    for (size_t i = 0; i < lights.size();) { lights[i].age += dt; if (lights[i].age > lights[i].life) lights.erase(lights.begin() + i); else i++; }
    for (size_t i = 0; i < rims.size();) { rims[i].age += dt; if (rims[i].age > rims[i].life) rims.erase(rims.begin() + i); else i++; }
  }
  bool idle() const { return !power || (lights.empty() && rims.empty() && charge < .004f && dark < .004f && white < .004f); }

  // Lumiere recue en un point, rouge vert bleu.
  void at(float x, float y, float o[3]) const {
    o[0] = o[1] = o[2] = 0; for (auto& l : lights) {
      float q = l.age / l.life, f = 1 - q, d; f *= f * std::min(1.f, l.age / .05f);
      if (l.kind == 2) d = std::fabs(y - (l.y + l.speed * l.age)); else { float u = x - l.x, v = y - l.y; d = std::sqrt(u * u + v * v); if (l.kind == 1) d = std::fabs(d - l.speed * l.age * (1 - .35f * q)); }
      if (l.kind == 2) f = std::sin(3.14159f * std::min(1.f, q)); float e = d / l.reach; if (e > 3) continue; add3(o, l.rgb, l.gain * f * std::exp(-e * e));
    }
  }
  // Eclaire les murs dans l'image du jeu, et assombrit autour de Pac-Man quand il meurt.
  void tint(uint32_t* img, const namco_t* m) {
    glow.assign(112 * 144 * 3, 0.f); if (idle()) return; const float k = strength();
    for (int r = 2; r < 34; r++) for (int c = 0; c < 28; c++) if (wall(m, c, r)) for (int j = 0; j < 8; j += 2) for (int i = 0; i < 8; i += 2) {
      int x = c * 8 + i, y = r * 8 + j, n = 0; for (int v = 0; v < 2; v++) for (int u = 0; u < 2; u++) n += (img[(y + v) * 224 + x + u] & 0xFFFFFF) != 0; if (!n) continue;
      float o[3]; at(x + 1.f, y + 1.f, o); add3(o, accent, charge * .38f); float t = std::max(o[0], std::max(o[1], o[2])) * k; if (t < .01f) continue; float* g = &glow[(size_t)((y / 2) * 112 + x / 2) * 3]; for (int q = 0; q < 3; q++) g[q] = o[q] * k * n * .25f;
      for (int v = 0; v < 2; v++) for (int u = 0; u < 2; u++) { uint32_t& p = img[(y + v) * 224 + x + u]; if (!(p & 0xFFFFFF)) continue; uint32_t w = p & 0xFF000000; for (int q = 0; q < 3; q++) { int s = 16 - 8 * q, a = p >> s & 255; float hot = std::min(1.f, t) * .35f; a = std::min(255, (int)(a + (255 * o[q] * k) * .8f + (255 - a) * hot * .6f)); w |= (uint32_t)a << s; } p = w; }
    }
    if (dark > .004f) for (int y = 0; y < 288; y++) for (int x = 0; x < 224; x++) if (uint32_t& p = img[y * 224 + x]; p & 0xFFFFFF) { int f = (int)(256 * dim((float)x, (float)y)); uint32_t v = (p & 0xFF000000) | ((p & 0xFF00FF) * f >> 8 & 0xFF00FF) | ((p & 0xFF00) * f >> 8 & 0xFF00); p = (v & 0xFFFFFF) ? v : v | 1; }
  }
  // Pose la lumiere sur le verre. k, x, y : agrandissement et place du jeu ; s : echelle de l'ecran.
  void light(Canvas& c, int k, int ox, int oy, float s, float day) {
    if (idle()) return; if (glow.size() != 112 * 144 * 3) glow.assign(112 * 144 * 3, 0.f); const float P = strength(); const int step = 2 * k, gx = (ox + step - 1) / step, gy = (oy + step - 1) / step, w = c.w / step + 3, h = c.h / step + 3; field.assign((size_t)w * h * 3, 0.f); const float x0 = (float)ox - gx * step, y0 = (float)oy - gy * step;
    for (int y = 0; y < 144; y++) for (int x = 0; x < 112; x++) { int X = x + gx, Yy = y + gy; if (X < w && Yy < h) for (int q = 0; q < 3; q++) field[((size_t)Yy * w + X) * 3 + q] = glow[(size_t)(y * 112 + x) * 3 + q] * 1.9f; }
    for (int i = 0; i < 2; i++) soften(w, h, 2);
    float edge[3] = {}; for (auto& r : rims) if (r.age > 0) { float q = r.age / r.life, f = std::min(1.f, r.age / .06f) * (1 - q) * (1 - q); add3(edge, r.rgb, r.gain * f); } add3(edge, accent, charge * .34f); add3(edge, 0xFFFFFF, white * .5f);
    spread(h, 16, [&](int from, int to) { for (int j = from; j < to; j++) for (int i = 0; i < w; i++) {
      float X = x0 + (i + .5f) * step, Yy = y0 + (j + .5f) * step, o[3]; at((X - ox) / k, (Yy - oy) / k, o); float d = std::max(0.f, std::min(std::min(X, c.w - X), std::min(Yy, c.h - Yy))) / s, e = std::exp(-d / 9) * .85f + std::exp(-d / 34) * .28f; float* f = &field[((size_t)j * w + i) * 3];
      add3(o, accent, charge * .10f / .42f); if (white > .004f) { float u = ((X - ox) / k - 112) / 70, v = ((Yy - oy) / k - 146) / 34; add3(o, 0xFFFFFF, white * .5f * std::exp(-u * u - v * v)); }
      for (int q = 0; q < 3; q++) f[q] += (o[q] * .42f + edge[q] * e) * P;
    } });
    // Vers des entiers : bleu, vert, rouge et assombrissement. En clair, la couleur se pose en retirant les autres.
    cells.resize((size_t)w * h * 4); const bool paper = day > .5f, deep = dark > .004f; const float fade = std::fabs(day * 2 - 1) * 255 * 64;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
      const float* f = &field[((size_t)j * w + i) * 3]; short* o = &cells[((size_t)j * w + i) * 4]; float v[3], top = 0; for (int q = 0; q < 3; q++) { v[q] = std::min(1.f, f[q]); if (paper) top = std::max(top, v[q]); }
      for (int q = 0; q < 3; q++) o[2 - q] = (short)((paper ? (v[q] - top) * .8f : v[q]) * fade); o[3] = deep ? (short)(16384 * dim((x0 + (i + .5f) * step - ox) / k, (y0 + (j + .5f) * step - oy) / k)) : 0;
    }
    // Agrandissement lisse : d'une case a la suivante, la lumiere avance d'un pas constant.
    const __m128i none = _mm_setzero_si128(), rgb = _mm_set_epi16(0, -1, -1, -1, 0, -1, -1, -1);
    spread(c.h, 32, [&](int from, int to) { std::vector<short> row((size_t)w * 4); for (int y = from; y < to; y++) {
      float fy = (y + .5f - y0) / step - .5f; int j = std::max(0, std::min(h - 2, (int)std::floor(fy))), v = (int)(256 * std::max(0.f, std::min(1.f, fy - j))); const short *a = &cells[(size_t)j * w * 4], *b = a + w * 4; for (int i = 0; i < w * 4; i++) row[i] = (short)(a[i] + ((b[i] - a[i]) * v >> 8));
      uint32_t* p = c.p + (size_t)y * c.w;
      for (int i = 0, x = (int)x0 + k; i + 1 < w && x < c.w; i++, x += step) {
        const short *l = &row[(size_t)i * 4], *r = l + 4; if (!deep && !((l[0] | l[1] | l[2] | r[0] | r[1] | r[2]) & ~31)) continue; short d[4]; for (int q = 0; q < 4; q++) d[q] = (short)((r[q] - l[q]) / step);
        __m128i at_ = _mm_loadl_epi64((const __m128i*)l), by = _mm_loadl_epi64((const __m128i*)d); at_ = _mm_unpacklo_epi64(at_, _mm_add_epi16(at_, by)); by = _mm_unpacklo_epi64(by, by); by = _mm_add_epi16(by, by);
        for (int u = x, e = std::min(c.w, x + step); u < e; u += 2, at_ = _mm_add_epi16(at_, by)) {   // deux points a la fois
          if (u < -1) continue; const bool two = u >= 0 && u + 1 < c.w; uint32_t t[2] = {0, 0}; if (!two) { if (u >= 0) t[0] = p[u]; if (u + 1 < c.w) t[1] = p[u + 1]; }
          __m128i px = _mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i*)(two ? p + u : t)), none), full = _mm_shufflehi_epi16(_mm_shufflelo_epi16(px, 0xFF), 0xFF);
          if (deep) { __m128i m = _mm_shufflehi_epi16(_mm_shufflelo_epi16(at_, 0xFF), 0xFF); px = _mm_or_si128(_mm_andnot_si128(rgb, px), _mm_and_si128(rgb, _mm_mulhi_epi16(_mm_slli_epi16(px, 2), m))); }
          px = _mm_min_epi16(_mm_add_epi16(px, _mm_and_si128(rgb, _mm_srai_epi16(at_, 6))), full); px = _mm_packus_epi16(px, px);
          if (two) _mm_storel_epi64((__m128i*)(p + u), px); else { _mm_storel_epi64((__m128i*)t, px); if (u >= 0) p[u] = t[0]; if (u + 1 < c.w) p[u + 1] = t[1]; }
        }
      }
    } });
  }
  // Change des que la lumiere change ; stable quand rien ne bouge, meme super-pastille active.
  uint64_t key() const { static uint64_t n = 0; if (!lights.empty() || !rims.empty()) return ++n | 1ull << 63; if (idle()) return 0; uint64_t v = 1469598103934665603ull; for (float f : {charge, dark, white, spotX, spotY}) v = (v ^ (uint32_t)std::lround(f * 1000)) * 1099511628211ull; return ((v ^ accent) * 1099511628211ull ^ (uint32_t)power) >> 1 | 1; }

private:
  struct Was { int eat = 0, fx = 0, st = 0, life = 0, pop = 0; bool power = false; } was; float since = 9; std::vector<float> glow, field, tmp; std::vector<short> cells;
  void add(const Light& l) { if (lights.size() < 12) lights.push_back(l); }
  float strength() const { return power == 1 ? .62f : 1.15f; }
  static void add3(float o[3], uint32_t c, float k) { o[0] += (c >> 16 & 255) / 255.f * k; o[1] += (c >> 8 & 255) / 255.f * k; o[2] += (c & 255) / 255.f * k; }
  float dim(float x, float y) const { float u = x - spotX, v = y - spotY, d = (u * u + v * v) / 900.f; return 1 - dark * .55f * (1 - std::exp(-d)); }
  void soften(int w, int h, int r) {
    tmp.resize(field.size()); const float k = 1.f / (2 * r + 1);
    auto pass = [&](const float* a, float* b, int n, int st, int lines, int next) { for (int l = 0; l < lines; l++) for (int q = 0; q < 3; q++) { const float* s = a + (size_t)l * next * 3 + q; float* o = b + (size_t)l * next * 3 + q; float v = 0; for (int i = 0; i <= r && i < n; i++) v += s[(size_t)i * st * 3]; for (int i = 0; i < n; i++) { o[(size_t)i * st * 3] = v * k; if (i + r + 1 < n) v += s[(size_t)(i + r + 1) * st * 3]; if (i - r >= 0) v -= s[(size_t)(i - r) * st * 3]; } } };
    pass(field.data(), tmp.data(), w, 1, h, w); pass(tmp.data(), field.data(), h, w, w, 1);
  }
};

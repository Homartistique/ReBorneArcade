// Neon : les murs eclairent le verre sous le plateau, dans leur propre couleur. Les evenements du jeu renforcent cette lumiere par endroits, puis elle revient en douceur.
// Les dessins de la borne ne changent pas. Tout se calcule sur une grille de cases de 2 x 2 points de la borne, agrandie en la lissant.
#pragma once
#include <algorithm>
#include <cmath>
#include <emmintrin.h>
#include <vector>
#include "game.h"
#include "ui.h"
#include "halo.h"
#include "parallel.h"

struct Neon {
  Halo halo;                                            // la lumiere elle-meme, sous le plateau
  int power = 1;                                        // 0 coupe, 1 doux, 2 fort
  uint32_t accent = 0x0A84FF;                           // couleur choisie dans Windows
  struct Light { float x, y, reach, speed, life, age, gain; uint32_t rgb; int kind; }; // en points de la borne ; kind : 0 halo, 1 anneau, 2 vague de bas en haut
  std::vector<Light> lights;
  float charge = 0, dark = 0, spotX = 112, spotY = 144, white = 0;                      // super-pastille, mort, record

  static float X(int x) { return 240.f - x; } static float Y(int y) { return y + 16.f; } // position d'un personnage a l'ecran
  static bool wall(const namco_t* m, int c, int r) { return c >= 0 && c < 28 && r >= 2 && r < 34 && (m->video_ram[0x40 + (27 - c) * 32 + r - 2] & 0xC0) == 0xC0; }
  static uint32_t fruit(int level) { static const uint32_t v[13] = {0xFF3030, 0xFF4060, 0xFFA030, 0xFFA030, 0xFF3838, 0xFF3838, 0x40E070, 0x40E070, 0xFFE040, 0xFFE040, 0xFFE860, 0xFFE860, 0x50E8FF}; return v[std::min(12, std::max(0, level))]; }

  void ghost(float x, float y, int n) { float k = .62f + .2f * n; add({x, y, 46.f + 12 * n, 0, .75f, 0, k, 0x3A78FF, 0}); add({x, y, 9, 210.f + 30 * n, .8f, 0, k * .9f, 0x59A8FF, 1}); }
  void eaten(float x, float y, uint32_t c) { add({x, y, 52, 0, .9f, 0, .8f, c, 0}); add({x, y, 10, 150, .8f, 0, .55f, c, 1}); }
  void cleared() { add({112, 290, 26, -330, 1.05f, 0, 1.f, 0x7FB8FF, 2}); }
  void clear() { lights.clear(); charge = dark = 0; was = Was(); }

  // A chaque image du jeu : ce qui vient de changer dans la memoire de la borne.
  void watch(Game& g, float dt) {
    if (!power) { clear(); return; }
    auto& R = g; int st = R.ram(0x4E04), mode = R.ram(0x4E00), eat = R.ram(0x4DA4), fx = R.ram(0x4EBC), die = R.ram(0x4DA5), life = R.ram(0x4E9C) & 1, pop = g.duo.s.on ? g.duo.s.pop.left : 0; bool power_ = R.ram(0x4DA6) != 0 && st == 3 && mode == 3; float px = X(R.ram(0x4D09)), py = Y(R.ram(0x4D08)); since += dt;
    if (mode == 3) { // 4DA4 designe le fantome touche : bleu, il est mange ; sinon c'est lui qui attrape Pac-Man
      if (!g.duo.s.on && eat >= 1 && eat <= 4 && !was.eat && R.ram(0x4DA6 + eat) && !die) ghost(X(R.ram(0x4CFF + 2 * eat)), Y(R.ram(0x4CFE + 2 * eat)), std::min(3, std::max(0, R.ram(0x4DD0) - 1)));
      if (pop > was.pop && since > .25f) { since = 0; ghost(X(g.duo.s.pop.x), Y(g.duo.s.pop.y), std::min(3, std::max(0, (g.duo.s.pop.shape >> 2) - 0x28))); }
      if ((fx & 4) && !(was.fx & 4)) eaten(px, py, fruit(R.ram(0x4E13)));
      if (st >= 0x0C && st < 0x20 && was.st == 3) cleared();
      if (power_ && !was.power) add({px, py, 10, 240, .9f, 0, .7f, accent, 1});
      if (life && !was.life) { add({px, py, 60, 0, 1.2f, 0, .5f, 0xFFF0B0, 0}); }
    }
    float to = die ? std::min(1.f, die / 9.f) : 0; if (die && dark < .02f) { spotX = px; spotY = py; } dark += (to - dark) * std::min(1.f, dt * (die ? 4.f : 2.2f)); charge += ((power_ ? 1.f : 0.f) - charge) * std::min(1.f, dt * (power_ ? 5.f : 1.8f));
    if (std::fabs(to - dark) < .004f) dark = to; if (std::fabs((power_ ? 1.f : 0.f) - charge) < .004f) charge = power_;
    was = {eat, fx, st, life, pop, power_}; step(dt);
  }
  void step(float dt) {
    for (size_t i = 0; i < lights.size();) { lights[i].age += dt; if (lights[i].age > lights[i].life) lights.erase(lights.begin() + i); else i++; }
  }

  // Renfort recu en un point.
  float at(float x, float y) const {
    float o = 0; for (auto& l : lights) {
      float q = l.age / l.life, f = 1 - q, d; f *= f * std::min(1.f, l.age / .05f);
      if (l.kind == 2) d = std::fabs(y - (l.y + l.speed * l.age)); else { float u = x - l.x, v = y - l.y; d = std::sqrt(u * u + v * v); if (l.kind == 1) d = std::fabs(d - l.speed * l.age * (1 - .35f * q)); }
      if (l.kind == 2) f = std::sin(3.14159f * std::min(1.f, q)); float e = d / l.reach; if (e > 3) continue; o += l.gain * f * std::exp(-e * e);
    }
    return o;
  }
  // Assombrit le plateau autour de Pac-Man quand il meurt.
  void tint(uint32_t* img) const {
    if (power && dark > .004f) for (int y = 0; y < 288; y++) for (int x = 0; x < 224; x++) if (uint32_t& p = img[y * 224 + x]; p & 0xFFFFFF) { int f = (int)(256 * dim((float)x, (float)y)); uint32_t v = (p & 0xFF000000) | ((p & 0xFF00FF) * f >> 8 & 0xFF00FF) | ((p & 0xFF00) * f >> 8 & 0xFF00); p = (v & 0xFFFFFF) ? v : v | 1; }
  }
  // Pose la lumiere sur le verre, comme une encre : sans blanchir ni changer de teinte, sur fond sombre comme sur fond clair. k, ox, oy : agrandissement et place du jeu.
  void light(Canvas& c, int k, int ox, int oy) {
    if (!power) return; const int step = 2 * k, gx = (ox + step - 1) / step, gy = (oy + step - 1) / step, w = c.w / step + 3, h = c.h / step + 3; const float x0 = (float)ox - gx * step, y0 = (float)oy - gy * step;
    halo.spread(w, h, gx, gy, field); cells.resize((size_t)w * h * 4); const float P = power == 1 ? 1.f : 1.8f, most = power == 1 ? .62f : .85f; const bool calm = lights.empty();
    // Vers des entiers : bleu, vert, rouge, et ce qui reste du verre.
    spread(h, 16, [&](int from, int to) { for (int j = from; j < to; j++) for (int i = 0; i < w; i++) {
      const float* f = &field[((size_t)j * w + i) * 4]; short* o = &cells[((size_t)j * w + i) * 4]; float x = (i - gx) * 2 + 1.f, y = (j - gy) * 2 + 1.f, m = dark > .004f ? dim(x, y) : 1, more = 1 + .5f * charge + .8f * white + (calm ? 0 : 1.4f * at(x, y));
      float a = f[3] < .002f ? 0 : most * (1 - std::exp(-f[3] * P * more)) * m * m; for (int q = 0; q < 3; q++) o[2 - q] = a > 0 ? (short)(f[q] / f[3] * a * 255 * 64) : 0; o[3] = (short)(16384 * (1 - a) * m);
    } });
    // Agrandissement lisse : d'une case a la suivante, la lumiere avance d'un pas constant.
    const __m128i none = _mm_setzero_si128(), rgb = _mm_set_epi16(0, -1, -1, -1, 0, -1, -1, -1);
    spread(c.h, 32, [&](int from, int to) { std::vector<short> row((size_t)w * 4); for (int y = from; y < to; y++) {
      float fy = (y + .5f - y0) / step - .5f; int j = std::max(0, std::min(h - 2, (int)std::floor(fy))), v = (int)(256 * std::max(0.f, std::min(1.f, fy - j))); const short *a = &cells[(size_t)j * w * 4], *b = a + w * 4; for (int i = 0; i < w * 4; i++) row[i] = (short)(a[i] + ((b[i] - a[i]) * v >> 8));
      uint32_t* p = c.p + (size_t)y * c.w;
      for (int i = 0, x = (int)x0 + k; i + 1 < w && x < c.w; i++, x += step) {
        const short *l = &row[(size_t)i * 4], *r = l + 4; if (l[3] == 16384 && r[3] == 16384) continue; short d[4]; for (int q = 0; q < 4; q++) d[q] = (short)((r[q] - l[q]) / step);
        __m128i at_ = _mm_loadl_epi64((const __m128i*)l), by = _mm_loadl_epi64((const __m128i*)d); at_ = _mm_unpacklo_epi64(at_, _mm_add_epi16(at_, by)); by = _mm_unpacklo_epi64(by, by); by = _mm_add_epi16(by, by);
        for (int u = x, e = std::min(c.w, x + step); u < e; u += 2, at_ = _mm_add_epi16(at_, by)) {   // deux points a la fois
          if (u < -1) continue; const bool two = u >= 0 && u + 1 < c.w; uint32_t t[2] = {0, 0}; if (!two) { if (u >= 0) t[0] = p[u]; if (u + 1 < c.w) t[1] = p[u + 1]; }
          __m128i px = _mm_unpacklo_epi8(_mm_loadl_epi64((const __m128i*)(two ? p + u : t)), none), full = _mm_shufflehi_epi16(_mm_shufflelo_epi16(px, 0xFF), 0xFF);
          { __m128i m = _mm_shufflehi_epi16(_mm_shufflelo_epi16(at_, 0xFF), 0xFF); px = _mm_or_si128(_mm_andnot_si128(rgb, px), _mm_and_si128(rgb, _mm_mulhi_epi16(_mm_slli_epi16(px, 2), m))); }
          px = _mm_min_epi16(_mm_add_epi16(px, _mm_and_si128(rgb, _mm_srai_epi16(at_, 6))), full); px = _mm_packus_epi16(px, px);
          if (two) _mm_storel_epi64((__m128i*)(p + u), px); else { _mm_storel_epi64((__m128i*)t, px); if (u >= 0) p[u] = t[0]; if (u + 1 < c.w) p[u + 1] = t[1]; }
        }
      }
    } });
  }
  // Change des que la lumiere change ; stable quand rien ne bouge, meme super-pastille active.
  uint64_t key() const { static uint64_t n = 0; if (!power) return 0; if (!lights.empty()) return ++n | 1ull << 63; uint64_t v = 1469598103934665603ull ^ halo.seen; for (float f : {charge, dark, white, spotX, spotY}) v = (v ^ (uint32_t)std::lround(f * 1000)) * 1099511628211ull; return ((v ^ (uint32_t)power) * 1099511628211ull) >> 1 | 1; }

private:
  struct Was { int eat = 0, fx = 0, st = 0, life = 0, pop = 0; bool power = false; } was; float since = 9; std::vector<float> field; std::vector<short> cells;
  void add(const Light& l) { if (lights.size() < 12) lights.push_back(l); }
  float dim(float x, float y) const { float u = x - spotX, v = y - spotY, d = (u * u + v * v) / 900.f; return 1 - dark * .55f * (1 - std::exp(-d)); }
};

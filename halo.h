// Neon sous le plateau : la lumiere part des traits du jeu, garde leur couleur et se pose sur le verre, jamais sur les traits.
// Calcul sur une grille de cases de 2 x 2 points de la borne. Chaque case : rouge, vert, bleu multiplies par la force, puis la force.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

struct Halo {
  enum { W = 112, H = 144 };
  std::vector<float> walls = std::vector<float>(W * H * 4), actors = walls; uint64_t seen = 0;   // seen change avec les traits eclaires
  static void dot(float* o, uint32_t c, float k) { if (!(c & 0xFFFFFF)) return; k *= .25f; for (int q = 0; q < 3; q++) o[q] += (c >> (16 - 8 * q) & 255) / 255.f * k; o[3] += k; }
  static void gather(const uint32_t* a, std::vector<float>& f, uint64_t& h) {
    std::fill(f.begin(), f.end(), 0.f); for (int y = 0; y < 288; y++) for (int x = 0; x < 224; x++) if (uint32_t c = a[y * 224 + x]; c & 0xFFFFFF) { dot(&f[(size_t)((y / 2) * W + x / 2) * 4], c, 1 - (c >> 24) / 255.f); h = (h ^ c ^ (uint64_t)(y * 224 + x) << 32) * 1099511628211ull; }
  }
  // plan : les murs ; live : au menu, les textes et personnages colores.
  void read(const uint32_t* plan, const uint32_t* live) { uint64_t h = 1469598103934665603ull; if (plan) gather(plan, walls, h); else std::fill(walls.begin(), walls.end(), 0.f); glowing = live != nullptr; if (live) gather(live, actors, h); seen = h; }

  // Flou en deux passages, r cases de chaque cote.
  static void soften(std::vector<float>& f, std::vector<float>& tmp, int w, int h, int r, int times) {
    tmp.resize(f.size()); const float k = 1.f / (2 * r + 1);
    auto pass = [&](const float* a, float* b, int n, int st, int lines, int next) { for (int l = 0; l < lines; l++) { const float* s = a + (size_t)l * next * 4; float* o = b + (size_t)l * next * 4; float v[4] = {}; for (int i = 0; i <= r && i < n; i++) for (int q = 0; q < 4; q++) v[q] += s[(size_t)i * st * 4 + q];
      for (int i = 0; i < n; i++) for (int q = 0; q < 4; q++) { o[(size_t)i * st * 4 + q] = std::max(0.f, v[q]) * k; if (i + r + 1 < n) v[q] += s[(size_t)(i + r + 1) * st * 4 + q]; if (i - r >= 0) v[q] -= s[(size_t)(i - r) * st * 4 + q]; } } };
    while (times--) { pass(f.data(), tmp.data(), w, 1, h, w); pass(tmp.data(), f.data(), h, w, w, 1); }
  }
  // Lumiere de chaque case de la fenetre (w x h, le jeu commence en gx, gy) dans out.
  void spread(int w, int h, int gx, int gy, std::vector<float>& out) {
    out.assign((size_t)w * h * 4, 0.f); auto lay = [&](const std::vector<float>& from, int r, int times, float k) {
      part.assign(out.size(), 0.f); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { int X = x + gx, Y = y + gy; if (X >= 0 && Y >= 0 && X < w && Y < h) for (int q = 0; q < 4; q++) part[((size_t)Y * w + X) * 4 + q] = from[(size_t)(y * W + x) * 4 + q]; }
      soften(part, tmp, w, h, r, times); for (size_t i = 0; i < out.size(); i++) out[i] += part[i] * k; };
    lay(walls, 1, 1, .75f); lay(walls, 3, 2, .7f); if (glowing) lay(actors, 1, 2, .8f);                    // un trait serre, puis un voile plus large
  }
private:
  std::vector<float> part, tmp; bool glowing = false;
};

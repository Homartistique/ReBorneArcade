// Acoustique du terrain. Rien ici ne connait la borne : on donne une grille (vide, ou matiere du mur) et deux positions, on recoit
// les rebonds a entendre. Une carte faite avec un editeur marchera donc sans rien changer, avec ses propres murs et matieres.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

struct Terrain {
  static constexpr int W = 28, H = 36;                  // en cases
  enum Matter : uint8_t { AIR, STONE, METAL, WOOD, MOSS, KINDS };
  uint8_t cell[H][W] = {};
  // Part du son renvoyee a chaque rebond, et part des aigus qui survit.
  static float bounce(int m) { static const float v[KINDS] = {0, .86f, .93f, .74f, .48f}; return v[m < KINDS ? m : (int)STONE]; }
  static float bright(int m) { static const float v[KINDS] = {0, .80f, .95f, .62f, .35f}; return v[m < KINDS ? m : (int)STONE]; }
  int at(int x, int y) const { return x < 0 || y < 0 || x >= W || y >= H ? (int)AIR : cell[y][x]; }
  static bool inside(float x, float y) { return x >= 0 && y >= 0 && x < W && y < H; }

  struct Hit { float dist; int matter; bool side; };    // side : mur vertical ; matter AIR : le son est sorti de la carte
  Hit cast(float x, float y, float dx, float dy, float most = 80) const {
    int cx = (int)std::floor(x), cy = (int)std::floor(y), sx = dx > 0 ? 1 : -1, sy = dy > 0 ? 1 : -1; const float big = 1e9f;
    float ex = std::fabs(dx) < 1e-6f ? big : 1 / std::fabs(dx), ey = std::fabs(dy) < 1e-6f ? big : 1 / std::fabs(dy), tx = ex == big ? big : (dx > 0 ? cx + 1 - x : x - cx) * ex, ty = ey == big ? big : (dy > 0 ? cy + 1 - y : y - cy) * ey;
    for (int i = 0; i < 100; i++) {
      bool side = tx < ty; float t = side ? tx : ty; if (t > most) return {most, AIR, side};
      if (side) { tx += ex; cx += sx; } else { ty += ey; cy += sy; }
      if (cx < 0 || cy < 0 || cx >= W || cy >= H) return {t, AIR, side}; if (int m = cell[cy][cx]) return {t, m, side};
    }
    return {most, AIR, false};
  }
  bool sees(float x, float y, float u, float v) const { float dx = u - x, dy = v - y, d = std::sqrt(dx * dx + dy * dy); return d < .01f || cast(x, y, dx / d, dy / d, d).dist >= d - .01f; }
  // Longueur du plus court chemin par les couloirs, en cases ; -1 s'il n'y en a pas.
  int walk(int x, int y, int u, int v) const {
    if (at(x, y) || at(u, v) || !inside((float)x, (float)y) || !inside((float)u, (float)v)) return -1; static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}}; int16_t reach[H][W]; memset(reach, -1, sizeof reach); int q[W * H], a = 0, b = 0; q[b++] = y * W + x; reach[y][x] = 0;
    while (a < b) { int c = q[a++], X = c % W, Y = c / W; if (X == u && Y == v) return reach[Y][X]; for (auto& d : D) { int i = X + d[0], j = Y + d[1]; if (i < 0 || j < 0 || i >= W || j >= H || cell[j][i] || reach[j][i] >= 0) continue; reach[j][i] = (int16_t)(reach[Y][X] + 1); q[b++] = j * W + i; } }
    return -1;
  }
};

// Ce que l'oreille recoit : quelques premiers rebonds distincts, puis une trainee.
struct Acoustics {
  static constexpr int TAPS = 20, RAYS = 96, DEPTH = 14, BINS = 160; static constexpr float TILE = 2.f, SOUND = 343.f, BIN = .0025f; // une case fait 2 m
  struct Tap { int delay = 0; float g[2] = {}; } tap[TAPS];
  float tail = 0, last = .8f, tone = .5f, open = 1, muffle = 0; // trainee : force, duree en s, aigus ; open : part du son qui s'echappe ; muffle : murs entre les deux

  // Le son part de (sx, sy) en rayons, rebondit sur les murs, et chaque rebond visible depuis l'oreille (ox, oy) s'entend.
  void trace(const Terrain& t, float sx, float sy, float ox, float oy) {
    float bins[2][BINS] = {}, path = 0, kept = 0, clear = 0; int hits = 0, gone = 0; uint32_t seed = 0x9E3779B9;
    for (int r = 0; r < RAYS; r++) {
      float a = (r + .5f) * 6.2831853f / RAYS, dx = std::cos(a), dy = std::sin(a), x = sx, y = sy, e = 1, len = 0;
      for (int b = 0; b < DEPTH; b++) {
        Terrain::Hit h = t.cast(x, y, dx, dy); if (!h.matter) { gone++; break; }
        len += h.dist; path += h.dist; hits++; e *= Terrain::bounce(h.matter); kept += Terrain::bounce(h.matter); clear += Terrain::bright(h.matter);
        x += dx * std::max(0.f, h.dist - .02f); y += dy * std::max(0.f, h.dist - .02f); if (h.side) dx = -dx; else dy = -dy;
        // Un mur n'est pas un miroir parfait : chaque rebond devie un peu, toujours de la meme facon pour un meme rayon.
        seed = seed * 1664525 + 1013904223; float j = ((int)(seed >> 16 & 1023) - 512) / 512.f * .22f, c = std::cos(j), s = std::sin(j), nx = dx * c - dy * s, ny = dx * s + dy * c; if (h.side ? nx * dx > 0 : ny * dy > 0) { dx = nx; dy = ny; }
        if (!t.sees(x, y, ox, oy)) continue;
        float u = x - ox, v = y - oy, d = std::sqrt(u * u + v * v), g = e * e / (1.5f + d) / (1 + len * .12f), pan = d < .3f ? 0 : u / d; int k = (int)((len + d) * TILE / SOUND / BIN); if (k >= BINS) break;
        bins[0][k] += g * (1 - .75f * std::max(0.f, pan)); bins[1][k] += g * (1 - .75f * std::max(0.f, -pan));
      }
    }
    for (auto& o : tap) o = Tap(); double all = 0;
    for (int n = 0; n < TAPS; n++) { int best = -1; float top = 0; for (int k = 0; k < BINS; k++) if (bins[0][k] + bins[1][k] > top) { top = bins[0][k] + bins[1][k]; best = k; } if (best < 0) break;
      seed = (uint32_t)best * 2654435761u; tap[n].delay = 40 + (int)((best + (seed >> 24) / 256.f) * BIN * 44100); float sign = seed >> 12 & 1 ? 1.f : -1.f; for (int c = 0; c < 2; c++) { tap[n].g[c] = bins[c][best] * sign; all += bins[c][best] * bins[c][best]; bins[c][best] = 0; } }
    open = (float)gone / RAYS; float R = hits ? kept / hits : .3f, mean = hits ? path / hits * TILE : 10; tone = hits ? clear / hits : .5f;
    // Force des premiers rebonds : proches des murs, ils sont forts ; en terrain ouvert, presque rien.
    float want = .52f * (1 - .6f * open) * std::min(1.f, R / .86f), k = all > 1e-9 ? want / (float)std::sqrt(all / 2) : 0; for (auto& o : tap) { o.g[0] *= k; o.g[1] *= k; }
    // Duree de la trainee : trajet moyen entre deux murs et perte a chaque rebond, fuites comprises (formule d'Eyring).
    float loss = -std::log(std::max(.05f, R * (1 - open * .35f))); last = std::min(2.6f, std::max(.25f, 13.8f * mean / (SOUND * loss) * .55f)); tail = .30f * (1 - .7f * open) * std::min(1.f, R / .86f);
    muffle = 0; if (!t.sees(sx, sy, ox, oy)) { int w = t.walk((int)sx, (int)sy, (int)ox, (int)oy); muffle = w < 0 ? .8f : std::min(.8f, .25f + w * .02f); }
  }
};

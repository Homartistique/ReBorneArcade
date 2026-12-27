// Trainees : chaque personnage laisse derriere lui une bande droite, aussi large que lui et dans sa couleur, qui s'efface en douceur. Elle passe sous le plateau.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

struct Trail {
  static constexpr int MOST = 64, HALF = 6, EDGE = HALF + 1; static constexpr float LONG = .50f, SHORT = .36f;   // demi-largeur en points de la borne ; duree en secondes, joueurs et fantomes
  struct Spot { int x, y; float life; } spot[MOST] = {}; int n = 0, dx = 0, dy = 0; uint32_t rgb = 0; float power = 0; int half = HALF;
  bool operator==(const Trail& o) const { if (n != o.n) return false; if (!n) return true; if (dx != o.dx || dy != o.dy || rgb != o.rgb || power != o.power) return false; for (int i = 0; i < n; i++) if (spot[i].x != o.spot[i].x || spot[i].y != o.spot[i].y || spot[i].life != o.spot[i].life) return false; return true; }
  // on : le personnage est la, en x, y ; dt : temps de jeu ecoule, 0 en pause.
  void follow(bool on, int x, int y, uint32_t c, float strength, float dt, bool small = false) {
    if (!on) { n = 0; return; } rgb = c; power = strength; half = small ? HALF - 1 : HALF; const float LIFE = small ? SHORT : LONG; if (dt <= 0) return;
    int kept = 0; for (int i = 0; i < n; i++) { spot[i].life -= dt / LIFE; if (spot[i].life > 0) spot[kept++] = spot[i]; } n = kept;
    const int d = n ? std::max(std::abs(x - spot[n - 1].x), std::abs(y - spot[n - 1].y)) : 1; if (d > 20) n = 0;   // tunnel ou retour au depart : on recommence
    if (n && d >= 1) { const int u = x - spot[n - 1].x, v = y - spot[n - 1].y, a = std::abs(u) >= std::abs(v) ? (u > 0) - (u < 0) : 0, b = a ? 0 : (v > 0) - (v < 0); if (a * dx + b * dy < 0) n = 0; dx = a; dy = b; } // demi-tour : l'ancienne bande serait devant
    if (d >= 1) { if (n == MOST) { std::copy(spot + 1, spot + n, spot); n--; } spot[n++] = {x, y, 1}; }
  }
  // Force de chaque point, de 0 a 255, dans une grille de w x h points dont le coin est en x0, y0 : un carre par etape du chemin, le plus fort l'emporte.
  // Elle fond vers l'arriere et sur ses deux bords.
  // Rien devant le centre du personnage : sinon la bande depasse devant lui et remplit sa bouche.
  void paint(uint8_t* a, int x0, int y0, int w, int h) const {
    if (!n) return; const int hx = spot[n - 1].x - x0, hy = spot[n - 1].y - y0;
    for (int i = 0; i < n; i++) { const float f = spot[i].life * spot[i].life * (3 - 2 * spot[i].life); const int X = spot[i].x - x0, Y = spot[i].y - y0; for (int y = std::max(0, Y - half); y < std::min(h, Y + half); y++) for (int x = std::max(0, X - half); x < std::min(w, X + half); x++) { if ((x - hx) * dx + (y - hy) * dy > -2 && std::abs(x - hx) <= EDGE && std::abs(y - hy) <= EDGE) continue; static const float soft[4] = {.30f, .62f, .87f, 1}; const int in = std::min(std::min(x - X + half, X + half - 1 - x) + (i && i < n - 1 && spot[i].y == spot[i - 1].y ? 9 : 0), std::min(y - Y + half, Y + half - 1 - y) + (i && i < n - 1 && spot[i].x == spot[i - 1].x ? 9 : 0)); const int v = (int)(255 * power * f * soft[std::min(3, in)]); uint8_t& o = a[y * w + x]; if (o < v) o = (uint8_t)v; } }
  }
};

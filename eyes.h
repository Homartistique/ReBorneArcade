// Mode facile : les yeux d'un fantome montrent la direction qu'il prendra au prochain virage ou croisement.
// On suit son couloir, puis on refait le choix de la borne (la case la plus proche de sa cible). Rien n'est ecrit
// dans la memoire de la borne : seul le dessin des yeux change (namco_t::look), donc le jeu en ligne reste d'accord.
#pragma once
#include <cstdint>
#include <cstdlib>

struct Eyes {
  static constexpr uint8_t AS_IS = 0xFF;                          // garder le dessin de la borne
  struct Turn { int y = 0, x = 0; uint8_t dir = AS_IS; };         // case du virage et direction choisie : 0 droite, 1 bas, 2 gauche, 3 haut
  static constexpr int STEP_Y[4] = {0, 1, 0, -1}, STEP_X[4] = {-1, 0, 1, 0}; // la borne compte les x de droite a gauche

  const namco_t* m; bool together;                                // together : deux Pac-Man, la cible est choisie par Duo::aim
  int ram(int a) const { return m->main_ram[a - 0x4C00]; }
  static int cell(int y, int x) { return (x - 0x20) * 32 + y - 0x20 + 0x40; }
  static bool inside(int y, int x) { return y >= 0x22 && y < 0x40 && x >= 0x1E && x < 0x3A; }
  bool open(int y, int x) const { return (m->video_ram[cell(y, x)] & 0xC0) != 0xC0; }
  // Autour de la maison, la borne ne laisse pas les fantomes choisir : ils vont tout droit.
  bool forced(int y, int x) const { return m->color_ram[cell(y, x)] == 0x1A; }

  // Cible du fantome g, en y | x << 8. Les additions sur 16 bits, avec leur retenue, sont celles de la borne.
  int target(int g) const {
    static const int corner[4] = {0x221D, 0x391D, 0x2040, 0x3B40};
    const int at = together ? 0x4DE0 + 4 * g : 0x4D39, way = together ? at + 2 : 0x4D1C;
    const int pac = ram(at) | ram(at + 1) << 8, vec = ram(way) | ram(way + 1) << 8;
    const bool chase = (ram(0x4DC1) & 1) || (g == 0 && ram(0x4DB6));
    if (!chase) return corner[g];
    if (g == 1) return (pac + 4 * vec) & 0xFFFF;
    if (g == 2) { const int t = (pac + 2 * vec) & 0xFFFF; return ((2 * t - ram(0x4D0A)) & 255) | ((2 * (t >> 8) - ram(0x4D0B)) & 255) << 8; }
    if (g == 3 && apart(ram(0x4D10), ram(0x4D11), pac) < 64) return corner[g];
    return pac;
  }
  static int apart(int y, int x, int t) { const int a = abs(y - (t & 255)), b = abs(x - (t >> 8)); return a * a + b * b; }

  // Prochain virage du fantome g ; AS_IS s'il est dans la maison, bleu, mange, ou s'il sort par le tunnel.
  Turn next(int g) const {
    Turn t; if (ram(0x4DA0 + g) != 1 || ram(0x4DA7 + g) || ram(0x4DAC + g)) return t;
    // La borne decide une case en avance : 4D0A est la case ou il entre, 4D2C ce qu'il y fera.
    int y = ram(0x4D0A + 2 * g), x = ram(0x4D0B + 2 * g), dir = ram(0x4D28 + g) & 3, decided = ram(0x4D2C + g) & 3;
    const int aim = target(g);
    for (int i = 0; i < 40 && inside(y, x); i++) {
      int ways = 0, best = dir, least = 1 << 30; const bool free = !forced(y, x);
      if (free) for (int d = 0; d < 4; d++) if (d != (dir ^ 2) && inside(y + STEP_Y[d], x + STEP_X[d]) && open(y + STEP_Y[d], x + STEP_X[d])) {
        ways++; const int f = apart(y + STEP_Y[d], x + STEP_X[d], aim); if (f <= least) { least = f; best = d; } // a egalite, la derniere direction gagne
      }
      if (i == 0) best = decided;
      if (ways > 1 || (best != dir && best != (dir ^ 2))) { t.y = y; t.x = x; t.dir = (uint8_t)best; return t; }
      dir = best; y += STEP_Y[dir]; x += STEP_X[dir];
    }
    return t;
  }
};

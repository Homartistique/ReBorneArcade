// En bas de l'ecran pendant une partie : temps ecoule, « LVL3 - fruit », et la liste des fruits qui se deroule au clic.
#pragma once
#include "menu.h"

struct Status {
  using Ink = uint32_t (*)(uint32_t);
  enum { TOP = 272, LEFT = 64, RIGHT = 220, MIDDLE = 112 };  // rangee du bas ; LEFT : apres trois vies ; milieu du chrono
  double time = 0;                                          // secondes de jeu depuis le debut de la partie, pauses exclues
  bool open = false, hot = false; float roll = 0;           // liste demandee ; souris sur le niveau ; deroulement de 0 a 1
  int from = RIGHT;                                         // bord gauche du texte cliquable

  static std::wstring clock(double t) { const int s = (int)t; wchar_t w[24]; if (s < 3600) swprintf(w, 24, L"%d:%02d", s / 60, s % 60); else swprintf(w, 24, L"%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60); return w; }

  // Efface les fruits de la borne dans l'image, pas dans sa memoire : le bug du niveau 256 reste.
  static void blank(uint32_t* out) { for (int y = TOP; y < 288; y++) std::fill(out + y * 224 + LEFT, out + (y + 1) * 224, 0u); }
  void bar(Menu& n, uint32_t* out, const namco_t* sys, int level, Ink ink) {
    n.img = out; n.m = sys; n.whole(); const int Y = TOP + 4;
    int w = 0; const std::wstring t = clock(time); for (wchar_t c : t) w += c == L':' ? 4 : 8;
    int x = MIDDLE - w / 2; for (wchar_t c : t) { n.glyph(c, c == L':' ? x - 2 : x, Y, ink(Menu::WHITE)); x += c == L':' ? 4 : 8; }
    const std::wstring word = L"LVL" + std::to_wstring(level); const uint32_t c = ink(hot || open ? Menu::YELLOW : Menu::WHITE);
    x = from = RIGHT - 16 - 16 - 8 * (int)word.size();
    for (wchar_t q : word) { n.glyph(q, x, Y, c); x += 8; }
    n.glyph(L'-', x + 4, Y, c); n.fruit(Fruit::of(Fruit::all(sys), level), RIGHT - 16, TOP);
  }
  bool on(int x, int y) const { return x >= from - 4 && x < 224 && y >= TOP - 4 && y < 288; }

  // La liste monte depuis la rangee du bas. dt : secondes ; quick : sans animation.
  static constexpr int ROW = 18, WIDE = 76, EDGE = 7;
  void list(Menu& n, uint32_t* out, const namco_t* sys, int level, float dt, bool quick) {
    const float to = open ? 1.f : 0.f; roll = quick ? to : open ? std::min(to, roll + dt * 6) : std::max(to, roll - dt * 8); if (roll <= 0) return;
    n.img = out; n.m = sys; n.whole(); const auto v = Fruit::all(sys); const int full = ROW * (int)v.size() + 2 * EDGE, H = std::max(16, (int)std::lround(full * roll * (2 - roll))), X = 220 - WIDE, Y = TOP - 4 - H;
    n.frame(X, Y, WIDE, H, 0); const Fruit& now = Fruit::of(v, level);
    for (int i = 0; i < (int)v.size() && EDGE + ROW * (i + 1) + EDGE <= H; i++) {
      const Fruit& f = v[i]; const int y = Y + EDGE + ROW * i + 1; n.fruit(f, X + 9, y);
      const std::wstring s = std::to_wstring(f.from) + (i + 1 == (int)v.size() ? L"+" : f.to > f.from ? L"-" + std::to_wstring(f.to) : L""); int x = X + 29; for (wchar_t c : s) { n.glyph(c, x, y + 4, &f == &now ? Menu::YELLOW : Menu::GREY); x += 8; }
    }
  }
};

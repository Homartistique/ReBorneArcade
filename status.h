// En bas de l'ecran pendant une partie : temps ecoule, « LEVEL 3 - fruit », et la liste des fruits qui se deroule au clic.
#pragma once
#include "menu.h"

struct Status {
  using Ink = uint32_t (*)(uint32_t);
  enum { TOP = 272, LEFT = 64, RIGHT = 216, MIDDLE = 90 };  // rangee du bas ; LEFT : apres trois vies ; milieu du chrono
  double time = 0;                                          // secondes de jeu depuis le debut de la partie, pauses exclues
  bool open = false, hot = false; float roll = 0;           // liste demandee ; souris sur le niveau ; deroulement de 0 a 1
  int from = RIGHT;                                         // bord gauche du texte cliquable

  // Fruits, lus dans la ROM en memoire : un par niveau, le dernier reste. from et to : niveaux, a partir de 1.
  struct Fruit { uint8_t tile, color; int from, to; };
  static constexpr int TABLE = 0x3B08, KINDS = 20;
  static std::vector<Fruit> fruits(const namco_t* m) {
    std::vector<Fruit> v; for (int i = 0; i < KINDS; i++) { const uint8_t* p = m->rom_cpu + TABLE + 2 * i; if (v.empty() || v.back().tile != p[0]) v.push_back({p[0], p[1], i + 1, i + 1}); else v.back().to = i + 1; } return v;
  }
  static const Fruit& of(const std::vector<Fruit>& v, int level) { for (auto& f : v) if (level <= f.to) return f; return v.back(); }
  // Quatre cases : en haut a droite, en haut a gauche, en bas a droite, en bas a gauche.
  static void fruit(Menu& n, const Fruit& f, int x, int y) {
    const namco_t* m = n.m; const uint8_t* pal = &m->palette_cache[(m->pal_select << 8) | (m->clut_select << 7)] + (f.color & 31) * 4;
    for (int q = 0; q < 4; q++) for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) if (int v = n.tilePx(f.tile + q, i, j)) {
      const uint32_t c = m->hw_colors[pal[v] & 31], rgb = (c & 255) << 16 | (c & 0xFF00) | (c >> 16 & 255); if (rgb) n.px(x + (q & 1 ? 0 : 8) + i, y + (q & 2 ? 8 : 0) + j, rgb);
    }
  }
  static std::wstring clock(double t) { const int s = (int)t; wchar_t w[24]; if (s < 3600) swprintf(w, 24, L"%d:%02d", s / 60, s % 60); else swprintf(w, 24, L"%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60); return w; }

  // Efface les fruits de la borne dans l'image, pas dans sa memoire : le bug du niveau 256 reste.
  static void blank(uint32_t* out) { for (int y = TOP; y < 288; y++) std::fill(out + y * 224 + LEFT, out + (y + 1) * 224, 0u); }
  void bar(Menu& n, uint32_t* out, const namco_t* sys, int level, Ink ink) {
    n.img = out; n.m = sys; n.whole(); const int Y = TOP + 4;
    int w = 0; const std::wstring t = clock(time); for (wchar_t c : t) w += c == L':' ? 4 : 8;
    int x = MIDDLE - w / 2; for (wchar_t c : t) { n.glyph(c, c == L':' ? x - 2 : x, Y, ink(Menu::WHITE)); x += c == L':' ? 4 : 8; }
    const std::wstring word = tr(L"LEVEL"), number = std::to_wstring(level); const uint32_t c = ink(hot || open ? Menu::YELLOW : Menu::WHITE);
    x = from = RIGHT - 16 - 16 - 8 * (int)(word.size() + number.size()) - 4;
    for (wchar_t q : word) { n.glyph(q, x, Y, c); x += 8; } x += 4; for (wchar_t q : number) { n.glyph(q, x, Y, c); x += 8; }
    n.glyph(L'-', x + 4, Y, c); fruit(n, of(fruits(sys), level), RIGHT - 16, TOP);
  }
  bool on(int x, int y) const { return x >= from - 4 && x < 224 && y >= TOP - 4 && y < 288; }

  // La liste monte depuis la rangee du bas. dt : secondes ; quick : sans animation.
  static constexpr int ROW = 18, WIDE = 76, EDGE = 7;
  void list(Menu& n, uint32_t* out, const namco_t* sys, int level, float dt, bool quick) {
    const float to = open ? 1.f : 0.f; roll = quick ? to : open ? std::min(to, roll + dt * 6) : std::max(to, roll - dt * 8); if (roll <= 0) return;
    n.img = out; n.m = sys; n.whole(); const auto v = fruits(sys); const int full = ROW * (int)v.size() + 2 * EDGE, H = std::max(16, (int)std::lround(full * roll * (2 - roll))), X = 220 - WIDE, Y = TOP - 4 - H;
    n.frame(X, Y, WIDE, H, 0); const Fruit& now = of(v, level);
    for (int i = 0; i < (int)v.size() && EDGE + ROW * (i + 1) + EDGE <= H; i++) {
      const Fruit& f = v[i]; const int y = Y + EDGE + ROW * i + 1; fruit(n, f, X + 9, y);
      const std::wstring s = std::to_wstring(f.from) + (i + 1 == (int)v.size() ? L"+" : f.to > f.from ? L"-" + std::to_wstring(f.to) : L""); int x = X + 29; for (wchar_t c : s) { n.glyph(c, x, y + 4, &f == &now ? Menu::YELLOW : Menu::GREY); x += 8; }
    }
  }
};

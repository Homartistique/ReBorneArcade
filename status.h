// En bas de l'ecran pendant une partie : temps du niveau (ou de la partie, au clic), « LVL3 - fruit », et la liste des fruits qui se deroule au clic.
#pragma once
#include "demo.h"
#include "menu.h"

struct Status {
  using Ink = uint32_t (*)(uint32_t);
  enum { TOP = 272, LEFT = 64, RIGHT = 220, MIDDLE = 112 };  // rangee du bas ; LEFT : apres trois vies ; milieu du chrono
  double time = 0;                                          // secondes de jeu depuis le debut de la partie, pauses exclues ; montrees a la fin
  // Chrono du niveau en cours, un par joueur (tour a tour). Il part quand on peut jouer, compte les vies perdues et s'arrete au niveau fini.
  struct Lap { int level = 0; bool going = false; double time = 0; } laps[2]; int who = 0;
  void begin() { time = 0; laps[0] = laps[1] = Lap(); who = 0; }
  // exact : temps mesure par l'enregistreur ou par la demo, le meme que celui des records ; negatif s'il n'y en a pas.
  void tick(int player, int level, int stage, double dt, double exact) {
    time += dt; who = player; Lap& l = laps[player]; if (l.level != level) { l = Lap(); l.level = level; }
    if (stage == Stage::PLAYING) l.going = true; if (exact >= 0) l.time = exact; else if (l.going && !Stage::cleared(stage)) l.time += dt;
  }
  // Au clic, le chrono passe du temps du niveau au temps total. Le mot NIVEAU ou TOTAL prend sa place un instant.
  bool total = false, lit = false; double notice = 0; int left = MIDDLE, right = MIDDLE;   // lit : souris dessus ; notice : secondes restantes du mot ; left, right : bords du chrono
  void flip() { total = !total; notice = 1; }
  bool onTime(int x, int y) const { return x >= left - 6 && x < right + 4 && y >= TOP - 4 && y < 288; }
  bool open = false, hot = false; float roll = 0;           // liste demandee ; souris sur le niveau ; deroulement de 0 a 1
  int from = RIGHT;                                         // bord gauche du texte cliquable

  // Efface les fruits de la borne dans l'image, pas dans sa memoire : le bug du niveau 256 reste.
  static void blank(uint32_t* out) { for (int y = TOP; y < 288; y++) std::fill(out + y * 224 + LEFT, out + (y + 1) * 224, 0u); }
  void bar(Menu& n, uint32_t* out, const namco_t* sys, int level, double dt, Ink ink) {
    n.img = out; n.m = sys; n.whole(); const int Y = TOP + 4;
    const std::wstring word = L"LVL" + std::to_wstring(level); const uint32_t c = ink(hot || open ? Menu::YELLOW : Menu::WHITE);
    int x = from = RIGHT - 16 - 16 - 8 * (int)word.size();
    for (wchar_t q : word) { n.glyph(q, x, Y, c); x += 8; }
    n.glyph(L'-', x + 4, Y, c); n.fruit(Fruit::of(Fruit::all(sys), level), RIGHT - 16, TOP);
    notice = std::max(0., notice - dt); const uint64_t ms = (uint64_t)((total ? time : laps[who].time) * 1000 + .5);
    int w = 0; const std::wstring t = notice > 0 ? tr(total ? L"TOTAL" : L"NIVEAU") : Progress::text(ms, false); const uint32_t tone = ink(lit || notice > 0 ? Menu::YELLOW : Menu::WHITE); for (wchar_t c : t) w += c == L':' ? 4 : 8;
    x = left = std::min(MIDDLE - w / 2, from - 4 - w); right = left + w; for (wchar_t c : t) { n.glyph(c, c == L':' ? x - 2 : x, Y, tone); x += c == L':' ? 4 : 8; }
  }
  bool on(int x, int y) const { return x >= from - 4 && x < 224 && y >= TOP - 4 && y < 288; }

  // La liste monte depuis la rangee du bas ; edge : son bord haut. dt : secondes ; quick : sans animation.
  static constexpr int ROW = 18, WIDE = 76, EDGE = 7; int edge = TOP;
  bool covers(int x, int y) const { return y >= edge && y < TOP - 4 && x >= 220 - WIDE && x < 220; }
  void list(Menu& n, uint32_t* out, const namco_t* sys, int level, float dt, bool quick) {
    const float to = open ? 1.f : 0.f; roll = quick ? to : open ? std::min(to, roll + dt * 6) : std::max(to, roll - dt * 8); edge = TOP; if (roll <= 0) return;
    n.img = out; n.m = sys; n.whole(); const auto v = Fruit::all(sys); const int full = ROW * (int)v.size() + 2 * EDGE, H = std::max(16, (int)std::lround(full * roll * (2 - roll))), X = 220 - WIDE, Y = edge = TOP - 4 - H;
    n.frame(X, Y, WIDE, H, 0); const Fruit& now = Fruit::of(v, level);
    for (int i = 0; i < (int)v.size() && EDGE + ROW * (i + 1) + EDGE <= H; i++) {
      const Fruit& f = v[i]; const int y = Y + EDGE + ROW * i + 1; n.fruit(f, X + 9, y);
      const std::wstring s = std::to_wstring(f.from) + (i + 1 == (int)v.size() ? L"+" : f.to > f.from ? L"-" + std::to_wstring(f.to) : L""); int x = X + 29; for (wchar_t c : s) { n.glyph(c, x, y + 4, &f == &now ? Menu::YELLOW : Menu::GREY); x += 8; }
    }
  }
};

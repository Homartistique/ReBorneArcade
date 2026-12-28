// Ce que le joueur a fait en solo : niveaux finis avec leur meilleur temps, et statistiques. main.cpp les garde dans ReBorneArcade.ini.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <string>
#include "game.h"

struct Progress {
  static constexpr int LEVELS = 256;                        // le 256 ne peut pas etre fini : c'est celui du bug
  uint32_t best[2][LEVELS + 1] = {};                        // par difficulte puis niveau, en millisecondes ; 0 : jamais fini
  bool demo[2][LEVELS + 1] = {};                            // une demo de ce temps est enregistree
  enum Count { GAMES, SECONDS, HIGHEST, GHOSTS, FRUITS, DOTS, LOST, COUNTS };
  static const wchar_t* key(int i) { static const wchar_t* const k[COUNTS] = {L"stat_parties", L"stat_secondes", L"stat_niveau", L"stat_fantomes", L"stat_fruits", L"stat_pastilles", L"stat_vies"}; return k[i]; }
  int count[COUNTS] = {}; double time = 0;                  // time : fraction de seconde pas encore comptee

  int finished(bool easy) const { int n = 0; for (int i = 1; i < LEVELS; i++) n += best[easy][i] != 0; return n; }
  // Niveaux que l'on peut lancer : ceux deja atteints, le suivant du dernier fini, et le 256.
  int reached(bool easy) const { int top = 1; for (int i = 1; i < LEVELS - 1; i++) if (best[easy][i]) top = i + 1; return top; }
  bool open(bool easy, int level) const { return level == LEVELS || level <= reached(easy); }
  // Trois unites au plus, de la plus grande a la plus petite : 50:529, 2:05:007, puis 1:02:42. exact : garder les milliemes apres une
  // heure, pour departager deux records. Le chrono s'arrete a 99:59:59.
  static std::wstring text(uint64_t ms, bool exact) {
    if (!exact) ms = std::min<uint64_t>(ms, 359999999); const unsigned h = (unsigned)(ms / 3600000), m = ms / 60000 % 60, s = ms / 1000 % 60, r = ms % 1000; wchar_t w[32];
    if (h) { swprintf(w, 32, L"%u:%02u:%02u", h, m, s); if (exact) swprintf(w + wcslen(w), 12, L":%03u", r); } else if (m) swprintf(w, 32, L"%u:%02u:%03u", m, s, r); else swprintf(w, 32, L"%u:%03u", s, r); return w;
  }

  // A appeler apres chaque pas du jeu en solo. seconds : temps reel de ce pas.
  struct Seen { int dots = 0, ghost = 0, fruit = 0, dead = 0; } seen;
  void begin() { seen = Seen(); count[GAMES]++; }
  void watch(Game& g, double seconds) {
    time += seconds; if (time >= 1) { time--; count[SECONDS]++; }
    if (g.ram(0x4E00) != Game::PLAY) return;
    const Seen now = {g.ram(0x4E0E), g.ram(0x4DA4) && !g.ram(0x4DA5), g.ram(0x4EBC) & 4, g.ram(0x4DA5) != 0};
    if (now.dots > seen.dots) count[DOTS] += now.dots - seen.dots;
    count[GHOSTS] += now.ghost && !seen.ghost; count[FRUITS] += now.fruit && !seen.fruit; count[LOST] += now.dead && !seen.dead; seen = now;
  }
};

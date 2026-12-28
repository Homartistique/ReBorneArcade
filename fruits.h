// Les fruits de la borne, lus dans la ROM en memoire : un par niveau, le dernier reste.
#pragma once
#include <cstdint>
#include <vector>

struct Fruit {
  uint8_t tile, color; int from, to;                        // from et to : niveaux, a partir de 1
  static constexpr int TABLE = 0x3B08, LEVELS = 20;
  static std::vector<Fruit> all(const namco_t* m) {
    std::vector<Fruit> v; for (int i = 0; i < LEVELS; i++) { const uint8_t* p = m->rom_cpu + TABLE + 2 * i; if (v.empty() || v.back().tile != p[0]) v.push_back({p[0], p[1], i + 1, i + 1}); else v.back().to = i + 1; } return v;
  }
  static const Fruit& of(const std::vector<Fruit>& v, int level) { for (auto& f : v) if (level <= f.to) return f; return v.back(); }
};

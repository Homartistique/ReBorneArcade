// Demo d'un niveau : l'etat de la borne au debut, puis les directions du joueur. La borne est exacte : les memes directions, aux memes
// pas de Game::QUANTUM, redonnent la meme partie. Aucun octet de la ROM n'est enregistre. Fonctionne en solo seulement.
#pragma once
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <vector>
#include "game.h"

struct Demo {
  // A augmenter si la borne, le mode facile (Game::setEasy) ou Shot changent : les anciennes demos ne seraient plus justes.
  static constexpr uint8_t RULES = 1;
  // Tout ce qui change pendant le jeu, sauf le son, que la borne refait a chaque image.
  struct Shot {
    z80_t cpu; uint64_t pins; int32_t vsync; uint8_t in0, in1, vector, interrupts, sound, beat, sprites[16], video[0x400], color[0x400], main[0x400];
    void take(const Game& g) {
      memset((void*)this, 0, sizeof *this); const namco_t* m = g.m; memcpy(&cpu, &m->cpu, sizeof cpu); pins = m->pins; vsync = m->vsync_count; in0 = m->in0; in1 = m->in1; vector = m->int_vector; interrupts = m->int_enable; sound = m->sound_enable; beat = g.duo.s.beat;
      memcpy(sprites, m->sprite_coords, sizeof sprites); memcpy(video, m->video_ram, sizeof video); memcpy(color, m->color_ram, sizeof color); memcpy(main, m->main_ram, sizeof main);
    }
    void give(Game& g) const {
      namco_t* m = g.m; memcpy(&m->cpu, &cpu, sizeof cpu); m->pins = pins; m->vsync_count = vsync; m->in0 = in0; m->in1 = in1; m->int_vector = vector; m->int_enable = interrupts; m->sound_enable = sound; g.duo.s.beat = beat;
      memcpy(m->sprite_coords, sprites, sizeof sprites); memcpy(m->video_ram, video, sizeof video); memcpy(m->color_ram, color, sizeof color); memcpy(m->main_ram, main, sizeof main);
    }
  };
  static_assert(std::is_trivially_copyable<Shot>::value, "Shot est ecrit tel quel dans le fichier");
  struct Head { char magic[4]; uint8_t rules, easy; uint16_t level, percent, size; uint32_t ms, moves, sum; }; // percent : vitesse ; size : taille de Shot ; sum : empreinte de la suite
  Head head = {{'R', 'B', 'D', 'M'}, RULES, 0, 0, 100, (uint16_t)sizeof(Shot), 0, 0, 0}; Shot shot = {};
  std::vector<uint8_t> moves;                               // suite de nombres : (pas depuis le changement precedent) << 4 | direction, par groupes de 7 bits

  static uint32_t digest(const uint8_t* p, size_t n, uint32_t h = 2166136261u) { while (n--) h = (h ^ *p++) * 16777619u; return h; }
  uint32_t digest() const { return digest(moves.data(), moves.size(), digest((const uint8_t*)&shot, sizeof shot)); }
  std::vector<uint8_t> pack() {
    head.moves = (uint32_t)moves.size(); head.sum = digest(); std::vector<uint8_t> b((const uint8_t*)&head, (const uint8_t*)&head + sizeof head);
    b.insert(b.end(), (const uint8_t*)&shot, (const uint8_t*)&shot + sizeof shot); b.insert(b.end(), moves.begin(), moves.end()); return b;
  }
  // Faux si le fichier est abime ou vient d'une autre version du jeu.
  bool unpack(const std::vector<uint8_t>& b) {
    const Head want = Demo().head; if (b.size() < sizeof head + sizeof shot) return false; memcpy(&head, b.data(), sizeof head);
    if (memcmp(head.magic, want.magic, 4) || head.rules != RULES || head.size != sizeof shot || b.size() != sizeof head + sizeof shot + head.moves) return false;
    memcpy(&shot, &b[sizeof head], sizeof shot); moves.assign(b.begin() + sizeof head + sizeof shot, b.end()); return head.sum == digest();
  }
};

// Etapes de la borne (4E04) utiles ici.
struct Stage { enum { PLAYING = 3, CLEARED = 0x0C, WIPE = 0x1E, BETWEEN = 0x22 }; static bool cleared(int s) { return s >= CLEARED && s <= BETWEEN; } };

struct Recorder {
  Demo demo; bool live = false; int done = 0;               // done : dernier niveau fini
  uint32_t wait = 0; int dir = -1; double us = 0;
  void reset() { live = false; done = 0; }
  // Un pas du jeu avec la direction a. Vrai quand un niveau vient d'etre fini : demo est alors complete.
  bool step(Game& g, uint8_t a) {
    if (live) { if (a != dir) { put((uint64_t)wait << 4 | a); dir = a; wait = 0; } wait++; us += Game::QUANTUM / g.rate(); }
    g.tick(a); const int stage = g.ram(0x4E04); if (g.ram(0x4E00) != Game::PLAY) return false;
    if (!live && stage == Stage::PLAYING && g.level() != done) { demo = Demo(); demo.head.easy = g.easy_; demo.head.level = (uint16_t)g.level(); demo.head.percent = (uint16_t)(g.speed * 100 + .5); demo.shot.take(g); live = true; dir = -1; wait = 0; us = 0; }
    else if (live && Stage::cleared(stage)) { live = false; done = g.level(); demo.head.ms = (uint32_t)(us / 1000 + .5); return true; }
    return false;
  }
  void put(uint64_t v) { do { demo.moves.push_back((uint8_t)((v & 127) | (v > 127 ? 128 : 0))); v >>= 7; } while (v); }
};

struct Player {
  Demo demo; size_t at = 0; uint64_t left = 0; int dir = 0, coming = 0; bool on = false, right = false; double us = 0; // right : le niveau a fini au temps annonce
  void start(Game& g, const Demo& d) {
    demo = d; at = 0; dir = 0; us = 0; right = false; on = true; g.load(*g.pristine); g.setEasy(d.head.easy != 0); g.duo.enable(false); g.first = 0; g.setSpeed(d.head.percent / 100.); demo.shot.give(g); fetch();
  }
  void fetch() { uint64_t v = 0; if (at >= demo.moves.size()) { left = ~0ull; return; } for (int s = 0; at < demo.moves.size() && s < 63; s += 7) { const uint8_t b = demo.moves[at++]; v |= (uint64_t)(b & 127) << s; if (!(b & 128)) break; } left = v >> 4; coming = v & 15; }
  // Un pas ; faux quand la demo est terminee.
  bool step(Game& g) {
    if (!left) { dir = coming; fetch(); } if (left != ~0ull) left--;
    const bool was = Stage::cleared(g.ram(0x4E04)); if (!was) us += Game::QUANTUM / g.rate();
    g.tick((uint8_t)dir); const int stage = g.ram(0x4E04); const bool now = Stage::cleared(stage); if (now && !was) right = (uint32_t)(us / 1000 + .5) == demo.head.ms;
    return on = !g.over() && !(now && stage >= Stage::WIPE) && us < demo.head.ms * 1000. + 5e6;
  }
};

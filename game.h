// Pilotage de la borne : demarrage silencieux, difficulte, vitesse, lancement d'une partie.
// Les adresses viennent des commentaires de paul-franke/Pacman-decompiled.
#pragma once
#include <cstdint>
#include <cstring>
#include <cstddef>
#include "duo.h"
#include "eyes.h"

struct Game {
  enum { ATTRACT = 1, PLAY = 3 };               // valeurs de 4E00
  namco_t* m = nullptr;
  uint8_t rom[0x4000];                          // programme d'origine, pour revenir a Normale
  int period = 0;
  Duo duo;
  bool silent = false;                          // vrai pendant l'avance rapide : ni image ni son

  uint8_t& ram(int a) { return m->main_ram[a - 0x4C00]; }
  uint8_t& vram(int a) { return m->video_ram[a - 0x4000]; }

  // La memoire de la borne au demarrage : on la passe en avance rapide, sans l'afficher.
  bool boot(namco_t* sys) {
    m = sys; memset(m->look, Eyes::AS_IS, sizeof m->look); memcpy(rom, m->rom_cpu, sizeof rom); period = m->sound.sample_period;
    duo.attach(m);
    if (!reachAttract()) return false;
    pristine = new Save; save(*pristine); return true;
  }
  bool reachAttract() {
    // Pendant l'autotest la RAM contient des motifs quelconques : on attend que l'etat soit stable et les reglages lus.
    silent = true; bool ok = false; int still = 0;
    for (int i = 0; i < 3000 && !ok; i++) {
      namco_exec(m, 10000);
      bool in = ram(0x4E00) == ATTRACT && ram(0x4E6F) >= 1 && ram(0x4E6F) <= 5 && ram(0x4E71) >= 0x10 && ram(0x4E6E) == 0;
      still = in ? still + 1 : 0; ok = still >= 100;
    }
    silent = false; return ok;
  }
  struct Record { uint8_t bcd[3], digits[8]; };
  Record record() { Record h; memcpy(h.bcd, &ram(0x4E88), 3); memcpy(h.digits, &vram(0x43EC), 8); return h; }
  void setRecord(const Record& h) { if (h.bcd[0] | h.bcd[1] | h.bcd[2]) { memcpy(&ram(0x4E88), h.bcd, 3); memcpy(&vram(0x43EC), h.digits, 8); } }
  // Le record en nombre, et l'inverse : la memoire de la borne et les six chiffres affiches (zeros de tete effaces).
  int high() { int v = 0; for (int i = 2; i >= 0; i--) { int b = ram(0x4E88 + i); v = v * 100 + (b >> 4) * 10 + (b & 15); } return v; }
  void setHigh(int v) {
    if (v < 0) v = 0; if (v > 999999) v = 999999; int n = v; for (int i = 0; i < 3; i++, n /= 100) ram(0x4E88 + i) = (uint8_t)(n / 10 % 10 << 4 | n % 10);
    for (int i = 0; i < 6; i++, v /= 10) vram(0x43ED + i) = v ? (uint8_t)(v % 10) : 0x40;
  }
  // Abandon d'une partie : on redemarre la borne en gardant le record.
  bool abort() {
    Record hi = record();
    memcpy(m->rom_cpu, rom, sizeof rom);        // le controle de la ROM veut les octets d'origine
    duo.enable(false); namco_input_clear(m, ~0u); namco_reset(m);
    bool ok = reachAttract();
    setRecord(hi); return ok;
  }
  // Etat complet de la machine sans l'image, pour revenir en arriere (jeu en ligne).
  struct Save { alignas(64) uint8_t m[offsetof(namco_t, fb)]; DuoState duo; };
  void save(Save& s) const { memcpy(s.m, m, sizeof s.m); s.duo = duo.s; }
  void load(const Save& s) { memcpy((void*)m, s.m, sizeof s.m); duo.s = s.duo; }
  Save* pristine = nullptr;                     // borne tout juste demarree : meme point de depart chez les deux joueurs

  // Une image de jeu a deux (50688 cycles, une interruption video).
  void frame(uint8_t a) { duo.prepare(); namco_input_clear(m, ~0u); m->in0 |= Duo::stick(a); namco_exec(m, 16500); duo.aim(); }
  // Image de plus, sans son ni image : rien n'en reste dans la sortie audio.
  void skip(uint8_t a) { auto keep = m->sound; bool was = silent, video = m->no_video; silent = m->no_video = duo.hush = true; frame(a); silent = was; m->no_video = video; duo.hush = false; m->sound = keep; }
  void duoFrame(uint8_t a, uint8_t b) {
    duo.s.in[0] = a; duo.s.in[1] = b; apply(); if (duo.s.pop.left) duo.s.pop.left--;
    if (!scene()) duo.s.pass = 0; else { duo.s.pass |= (a & SKIP ? 1 : 0) | (b & SKIP ? 2 : 0); if (duo.s.pass == 3) endScene(); }
    if (pordFrame(a) || matchFrame()) return;
    int n = duo.hurry(); while (--n > 0 && duo.hurry() > 1) skip(a);
    frame(a);
    if (duo.eating()) { int k = 0; do { duo.capture(); last = duo.special(); skip(a); } while (last && ++k < 150); if (!m->no_video) redraw(); }
  }
  bool last = false;
  // Intermedes. SKIP : bit envoye avec les directions, pour que les deux PC le passent a la meme image.
  static constexpr uint8_t SKIP = 0x20;
  bool scene() { return ram(0x4E00) == PLAY && ram(0x4E04) == 0x20; }
  // Va directement a la fin : etapes de l'intermede a zero, minuteries en attente (16 de 3 octets) effacees. L'etape 22 coupe la musique.
  void endScene() { ram(0x4E06) = ram(0x4E07) = ram(0x4E08) = 0; for (int a = 0x4C90; a < 0x4CC0; a++) ram(a) = 0; ram(0x4E04) = 0x22; }
  // Seul, le jeu avance sans suivre les images : on attend la fin du travail de l'interruption video avant de toucher a la memoire.
  void skipScene() { for (int i = 0; i < 80 && m->vsync_count > 1600; i++) namco_exec(m, 500); if (scene()) endScene(); }
  // Le niveau 256 garde le bug de la borne : son compteur deborde et les fruits effacent la moitie du labyrinthe.
  static constexpr int LAST = 255;               // dernier niveau entier
  int level() { return ram(0x4E13) + 1; }
  int first = 0;                                // niveau de depart, compte a partir de 0
  // F10 en ligne. Vrai si la borne est figee pendant cette image.
  Save* before = nullptr;
  bool pordFrame(uint8_t a) {
    enum { BETWEEN = 0x22, PLAYING = 3, DIED = 4, CLEARED = 0x0C }; // valeurs de 4E04
    Pord& p = duo.s.pord; const bool key = a & Pord::KEY; if (key && !p.held && !p.stage && !duo.s.match.on() && ram(0x4E00) == PLAY) p.armed = 1; p.held = key;
    const int st = ram(0x4E04); auto go = [&](uint8_t stage) { p.stage = stage; p.t = 0; };
    if (p.armed && !p.stage && ram(0x4E00) == PLAY && st == BETWEEN) {
      p.armed = 0; if (!before) before = new Save; save(*before);
      uint32_t h = 2166136261u; for (int i = 0; i < 0x300; i++) h = (h ^ m->main_ram[i]) * 16777619u; p.draw_lots(h); go(Pord::INTRO);
    } else if (p.stage == Pord::ROUND) {
      duo.banish(); if (p.away) p.away--;
      if (st == PLAYING) {
        if (!p.live) { p.live = 1; p.scared = p.half = 0; p.away = p.fear = p.t = 0; }
        // Une nouvelle super-pastille quand il n'y en a plus.
        const uint16_t* c = Duo::corners(); int full = 0; for (int i = 0; i < 4; i++) full += m->video_ram[c[i]] == 0x14;
        if (full || ram(0x4DA6)) p.t = 0; else if (++p.t >= Pord::AGAIN) { p.t = 0; uint32_t h = (ram(0x4DC9) | ram(0x4DCA) << 8 | ram(0x4E0E) << 16) * 2654435761u; m->video_ram[c[h >> 30]] = 0x14; ram(0x4E0E)--; }
      } else if (p.live) { p.live = 0; const bool died = st >= DIED && st < CLEARED; if (!died || ++p.lost >= Pord::CHANCES) { p.caught = died; go(Pord::RESULT); } }
      if (p.stage == Pord::ROUND) chances(p);
    }
    if (!p.frozen()) return false;
    p.t++; namco_hush(m, 16500);
    if (p.stage == Pord::INTRO && p.t >= Pord::INTRO_END) { p.live = p.caught = p.scared = p.half = p.lost = 0; p.away = p.fear = 0; go(Pord::ROUND); chances(p); }
    else if (p.stage == Pord::RESULT && p.t >= Pord::RESULT_END) {
      auto snd = m->sound; const bool blind = m->no_video; load(*before); m->sound = snd; m->no_video = blind; duo.s.pord.held = key; ram(0x4E13)++;
      const int at = ram(0x4E0A) | ram(0x4E0B) << 8; if (at < 0x4000 && m->rom_cpu[at] != 0x14) { ram(0x4E0A) = (uint8_t)(at + 1); ram(0x4E0B) = (uint8_t)((at + 1) >> 8); }
    }
    return true;
  }
  void chances(const Pord& p) { ram(0x4E14) = (uint8_t)(Pord::CHANCES - p.lost); ram(0x4E15) = (uint8_t)(ram(0x4E14) - 1); }
  // Versus et Pastille Royale : manches, chronometre et resultats. Vrai si la borne est figee pendant cette image.
  bool matchFrame() {
    enum { WIPE = 0x1E, BETWEEN = 0x22, DRAW = 0x23, PLAYING = 3, DIED = 4, CLEARED = 0x0C };
    Match& k = duo.s.match; Pord& p = duo.s.pord; if (ram(0x4E00) != PLAY) return false;
    if (!k.on()) { if (first && ram(0x4E04) == 1) ram(0x4E13) = (uint8_t)first; return false; }
    const int st = ram(0x4E04); if (k.stage == Match::OVER) { namco_hush(m, 16500); return true; }
    auto finish = [&](int winner) { k.winner = (uint8_t)winner; if (winner < 2) k.wins[winner]++; k.stage = Match::RESULT; k.t = 0; k.power = k.bump[0] = k.bump[1] = 0; };
    if (k.stage == Match::RESULT) {
      namco_hush(m, 16500); if (++k.t < Match::RESULT_END) return true;
      if (k.last()) { k.stage = Match::OVER; return true; }
      // Manche suivante : comme apres un niveau reussi, sans l'intermede.
      k.round++; k.stage = Match::ROUND; k.live = 0; k.t = k.clock = 0; assign(); duo.use(false);
      ram(0x4E13) = 0; ram(0x4E04) = WIPE; ram(0x4EAC) = ram(0x4EBC) = 0; for (int a = 0x4D00; a < 0x4D08; a++) ram(a) = 0; ram(0x4DA4) = ram(0x4DA5) = ram(0x4DD2) = ram(0x4DD3) = ram(0x4DD4) = 0;
      return false;
    }
    if (st == DRAW) { ram(0x4E13) = (uint8_t)k.level(); const int at = difficulty(k.level()); ram(0x4E0A) = (uint8_t)at; ram(0x4E0B) = (uint8_t)(at >> 8); }
    ram(0x4E14) = 1; ram(0x4E15) = 0; ram(0x4E83) |= 1; ram(0x4E87) |= 1; // ni vies en reserve, ni vie en plus
    if (p.away) p.away--;
    for (uint8_t& b : k.bump) if (b) b--;
    if (k.versus()) duo.banish();
    if (st == PLAYING) {
      if (!k.live) { k.live = 1; if (k.duel()) duo.deal(); }
      if (!k.duel() || ram(0x4DA5)) return false;
      k.clock++; ram(0x4DBD) = (uint8_t)Match::FRIGHT; ram(0x4DBE) = Match::FRIGHT >> 8;
      if (ram(0x4E0E) >= Match::BOARD) duo.refill();
      if (k.clock >= Match::LIMIT) { finish(Match::NOBODY); return true; }
    } else if (k.live) {
      const bool died = st >= DIED && st < CLEARED;
      if (k.versus()) finish(died ? k.hunter() : !k.hunter()); else finish(died ? !duo.s.swapped : Match::NOBODY);
      return true;
    }
    return false;
  }
  // Versus : chacun son tour dirige le fantome.
  void assign() { Pord& p = duo.s.pord; p = Pord{}; p.who = (uint8_t)duo.s.match.hunter(); }
  // Reglages de vitesse de la borne pour un niveau, comptes a partir de 0. La table finit par 14.
  int difficulty(int level) { int at = duo.s.match.start; while (level-- > 0 && m->rom_cpu[at] != 0x14) at++; return at; }
  void redraw() { namco_decode(m); }
  int score(int p) { int v = 0; for (int i = 2; i >= 0; i--) { int b = ram(0x4E80 + p * 4 + i); v = v * 100 + (b >> 4) * 10 + (b & 15); } return v; }

  // Partie en solo : pas fixes, pour qu'une demo se rejoue a l'identique (demo.h). a : 1 haut, 2 gauche, 4 droite, 8 bas.
  static constexpr int QUANTUM = 1000;           // microsecondes de la borne
  void tick(uint8_t a) { if (first && ram(0x4E00) == PLAY && ram(0x4E04) == 1) ram(0x4E13) = (uint8_t)first; apply(); namco_input_clear(m, ~0u); m->in0 |= Duo::stick(a); namco_exec(m, QUANTUM); }

  void run(int ms) { for (int i = 0; i < ms; i++) namco_exec(m, 1000); }

  // 1.0 = vitesse de la borne. Seul le jeu lui-meme change de vitesse : la musique de debut, la mort et les intermedes
  // restent a 100 %. L'appelant etire le temps emule selon rate() ; ici on garde la hauteur et la duree des sons.
  double speed = 1;
  double rate() { return ram(0x4E00) == PLAY && ram(0x4E04) == 3 && !ram(0x4DA5) ? speed : 1; }
  void apply() { double s = rate(); duo.den = (int)(4 * s + .5); m->sound.sample_period = (int)(period * s + .5); m->sound.freq_scale = (uint32_t)(65536 / s + .5); }
  void setSpeed(double s) { speed = s; apply(); }

  bool easy_ = false;
  // Mode facile : ou regardent les fantomes. A appeler avant chaque image affichee.
  void eyes() {
    const bool on = easy_ && ram(0x4E00) == PLAY && ram(0x4E04) == 3 && !ram(0x4DA5); const Eyes e{m, duo.s.on};
    for (int g = 0; g < 4; g++) m->look[g] = on ? e.next(g).dir : Eyes::AS_IS;
  }
  void setEasy(bool easy) {
    easy_ = easy; uint8_t* r = m->rom_cpu; memcpy(r, rom, sizeof rom); Duo::soundPatch(r); if (!easy) return;
    // Fantomes : 7 tables de 42 octets, chacune avec des motifs de 32 bits (un bit = un pas).
    // On retire environ un pas sur douze a Blinky presse (+8, +C) et aux fantomes normaux (+10).
    for (int t = 0; t < 7; t++) for (int o : {0x08, 0x0C, 0x10}) slower(r + 0x330F + t * 42 + o);
    r[0x0EF9] = 0x8F;                           // fruit : 15 s au lieu de 10
    // Super-pastilles : 1,5 fois plus longtemps, et jamais moins d'une seconde.
    for (int i = 0; i < 9; i++) { uint8_t* p = r + 0x0861 + 2 * i; int v = (p[0] | p[1] << 8) * 3 / 2; if (v < 0x78) v = 0x78; p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
    // Une vie tous les 7500 points. A chaque ajout de points, H = milliers (BCD, modulo 100) et 4E81 donne les centaines : le score
    // vaut u demi-milliers, de 0 a 199. 4E83 (4E87 pour le joueur 2) retient le dernier palier atteint, S = 2,5 x sa valeur, le bit 0
    // servant a la borne. Quand u a avance de 15, on passe au palier suivant et on appelle la routine d'origine (2B33).
    static const uint8_t call1[] = {0xCD,0x40,0x0F, 0,0,0,0,0};
    static const uint8_t life[] = {0xE5,0x7C,0xE6,0xF0,0x0F,0x0F,0x0F,0x6F,0x85,0x85,0x6F,0x7C,0x95,0x6F,0x1B,0x1A,0x13,0xE6,0x0F,0xFE,0x05,0x3F,0x7D,0x8D,0x6F,0x13,0x1A,0xE6,0xFE,0x67,0x0F,0x84,0x84,0x67,0x7D,0x94,0x30,0x02,0xC6,0xC8,0xE1,0xFE,0x0F,0x38,0x10,0x1A,0xE6,0xFE,0xC6,0x06,0xFE,0x50,0x38,0x02,0xD6,0x50,0x12,0x1B,0xC3,0x33,0x2B,0x1B,0xC9}; // 64 octets au plus : la suite commence en 0F80
    memcpy(r + 0x2A7E, call1, sizeof call1); memcpy(r + 0x0F40, life, sizeof life);
    // L'affichage d'origine n'affiche plus rien a partir de 6 vies en reserve : on montre 5 icones.
    static const uint8_t call2[] = {0xCD,0x80,0x0F, 0x28,0x0D, 0,0,0};
    static const uint8_t show[] = {0x78, 0xA7, 0xC8, 0xFE,0x06, 0xD8, 0x06,0x05, 0x78, 0xA7, 0xC9};
    memcpy(r + 0x2B4F, call2, sizeof call2); memcpy(r + 0x0F80, show, sizeof show);
  }
  static void slower(uint8_t* p) {
    int at[32], n = 0; for (int i = 0; i < 32; i++) if (p[i >> 3] >> (i & 7) & 1) at[n++] = i;
    int cut = n / 12 > 1 ? n / 12 : 1; if (n > 4) for (int c = 0; c < cut; c++) { int b = at[(2 * c + 1) * n / (2 * cut)]; p[b >> 3] &= ~(1 << (b & 7)); }
  }

  // Piece + bouton de depart, en avance rapide, jusqu'a la musique de debut. level : niveau de depart en solo.
  bool start(int players, bool easy, bool together = false, const Rules* rules = nullptr, int level = 1) {
    setEasy(easy); duo.enable(together); silent = true; first = level - 1;
    if (first) { duo.s.match.start = ram(0x4E73); ram(0x4E73) = (uint8_t)difficulty(first); } // la borne doit repartir de pristine ensuite
    if (rules) {
      Match& k = duo.s.match; k.start = ram(0x4E73); k.mode = rules->mode; k.rounds = rules->rounds[k.mode]; k.ghosts = rules->ghosts[k.mode];
      if (k.mode != Rules::NORMAL) { k.stage = Match::ROUND; assign(); ram(0x4E6F) = 1; }
      else { ram(0x4E6F) = rules->lives; first = rules->level - 1; ram(0x4E73) = (uint8_t)difficulty(first); }
    }
    for (int i = 0; i < players; i++) { namco_input_set(m, NAMCO_INPUT_P1_COIN); run(100); namco_input_clear(m, ~0u); run(600); }
    bool ok = false; namco_input_set(m, players > 1 ? NAMCO_INPUT_P2_START : NAMCO_INPUT_P1_START);
    for (int i = 0; i < 5000 && !ok; i++) { namco_exec(m, 1000); ok = ram(0x4E00) == PLAY || (ram(0x4E00) == 2 && ram(0x4E03) >= 2); }
    namco_input_clear(m, ~0u);
    // A deux, chaque image commence juste avant l'interruption video : elle contient toujours un tour de jeu entier.
    if (together) for (int i = 0; i < 60 && m->vsync_count > 1600; i++) namco_exec(m, 500);
    silent = false; return ok;
  }
  // Derniere vie perdue : la borne affiche GAME OVER, le chrono s'arrete.
  bool ending() { return over() || (ram(0x4E04) >= 5 && ram(0x4E04) <= 7); }
  bool over() { return ram(0x4E00) == ATTRACT || duo.s.match.stage == Match::OVER; }
  // Resultat d'un joueur : manches gagnees en Pastille Royale, points sinon.
  int result(int p) { return duo.s.match.duel() ? duo.s.match.wins[p] : score(p); }
};

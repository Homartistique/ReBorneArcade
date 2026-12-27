// Pilotage de la borne : demarrage silencieux, difficulte, vitesse, lancement d'une partie.
// Les adresses viennent des commentaires de paul-franke/Pacman-decompiled.
#pragma once
#include <cstdint>
#include <cstring>
#include <cstddef>
#include "duo.h"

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
    m = sys; memcpy(rom, m->rom_cpu, sizeof rom); period = m->sound.sample_period;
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
    int n = duo.hurry(); while (--n > 0 && duo.hurry() > 1) skip(a);
    frame(a);
    if (duo.eating()) { int k = 0; do { duo.capture(); last = duo.special(); skip(a); } while (last && ++k < 150); if (!m->no_video) redraw(); }
  }
  bool last = false;
  void redraw() { namco_decode(m); }
  int score(int p) { int v = 0; for (int i = 2; i >= 0; i--) { int b = ram(0x4E80 + p * 4 + i); v = v * 100 + (b >> 4) * 10 + (b & 15); } return v; }

  void run(int ms) { for (int i = 0; i < ms; i++) namco_exec(m, 1000); }

  // 1.0 = vitesse de la borne. Seul le jeu lui-meme change de vitesse : la musique de debut, la mort et les intermedes
  // restent a 100 %. L'appelant etire le temps emule selon rate() ; ici on garde la hauteur et la duree des sons.
  double speed = 1;
  double rate() { return ram(0x4E00) == PLAY && ram(0x4E04) == 3 && !ram(0x4DA5) ? speed : 1; }
  void apply() { double s = rate(); duo.den = (int)(4 * s + .5); m->sound.sample_period = (int)(period * s + .5); m->sound.freq_scale = (uint32_t)(65536 / s + .5); }
  void setSpeed(double s) { speed = s; apply(); }

  void setEasy(bool easy) {
    uint8_t* r = m->rom_cpu; memcpy(r, rom, sizeof rom); Duo::soundPatch(r); if (!easy) return;
    // Fantomes : 7 tables de 42 octets, chacune avec des motifs de 32 bits (un bit = un pas).
    // On retire environ un pas sur douze a Blinky presse (+8, +C) et aux fantomes normaux (+10).
    for (int t = 0; t < 7; t++) for (int o : {0x08, 0x0C, 0x10}) slower(r + 0x330F + t * 42 + o);
    r[0x0EF9] = 0x8F;                           // fruit : 15 s au lieu de 10
    // Super-pastilles : 1,5 fois plus longtemps, et jamais moins d'une seconde.
    for (int i = 0; i < 9; i++) { uint8_t* p = r + 0x0861 + 2 * i; int v = (p[0] | p[1] << 8) * 3 / 2; if (v < 0x78) v = 0x78; p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
    // Une vie tous les 5000 points. A chaque ajout de points, H = milliers (BCD, modulo 100). On range la
    // tranche de 5000 dans 4E83 (4E87 pour le joueur 2) et on appelle la routine d'origine quand elle change.
    static const uint8_t call1[] = {0xCD,0x40,0x0F, 0,0,0,0,0};
    static const uint8_t life[] = {0x7C, 0xE6,0x0F, 0xFE,0x05, 0x3E,0x00, 0x38,0x02, 0x3E,0x02, 0x6F, 0x7C, 0xE6,0xF0, 0xB5, 0x13, 0x6F, 0x1A,
      0xE6,0xFE, 0xBD, 0x7D, 0x20,0x02, 0x1B, 0xC9, 0x12, 0x1B, 0xC3,0x33,0x2B};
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

  // Piece + bouton de depart, en avance rapide, jusqu'a la musique de debut.
  bool start(int players, bool easy, bool together = false) {
    setEasy(easy); duo.enable(together); silent = true;
    for (int i = 0; i < players; i++) { namco_input_set(m, NAMCO_INPUT_P1_COIN); run(100); namco_input_clear(m, ~0u); run(600); }
    bool ok = false; namco_input_set(m, players > 1 ? NAMCO_INPUT_P2_START : NAMCO_INPUT_P1_START);
    for (int i = 0; i < 5000 && !ok; i++) { namco_exec(m, 1000); ok = ram(0x4E00) == PLAY || (ram(0x4E00) == 2 && ram(0x4E03) >= 2); }
    namco_input_clear(m, ~0u);
    // A deux, chaque image commence juste avant l'interruption video : elle contient toujours un tour de jeu entier.
    if (together) for (int i = 0; i < 60 && m->vsync_count > 1600; i++) namco_exec(m, 500);
    silent = false; return ok;
  }
  bool over() { return ram(0x4E00) == ATTRACT; }
};

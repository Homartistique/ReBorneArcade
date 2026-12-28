// Parties a deux, en ligne ou sur le meme PC : normale, versus (un joueur dirige un fantome) ou Pastille Royale, avec leurs reglages et le compte des manches.
#pragma once
#include <cstdint>

struct Rules {
  enum { NORMAL, VERSUS, DUEL, MODES, TURNS = MODES };           // TURNS : tour a tour, sur le meme PC seulement
  static constexpr int LIVES = 5, LEVELS = 20;
  uint8_t mode = NORMAL, lives = 3, level = 1, rounds[MODES] = {1, 4, 5}, ghosts[MODES] = {4, 2, 2};
  // Manches : par paires en versus, pour que chacun soit fantome autant de fois ; un nombre impair en Pastille Royale.
  static int least(int m) { return m == VERSUS ? 2 : 3; }
  static int most(int m) { return m == VERSUS ? 10 : 9; }
  static int few(int m) { return m == VERSUS ? 1 : 0; }           // fantomes de la borne en plus des joueurs
  static int many(int m) { return m == VERSUS ? 3 : 4; }
  static uint8_t in(int v, int a, int b) { return (uint8_t)(v < a ? a : v > b ? b : v); }
  void tidy() {
    if (mode >= MODES) mode = NORMAL;
    lives = in(lives, 1, LIVES); level = in(level, 1, LEVELS);
    for (int m = VERSUS; m < MODES; m++) { rounds[m] = in(rounds[m], least(m), most(m)); if ((rounds[m] - least(m)) & 1) rounds[m]--; ghosts[m] = in(ghosts[m], few(m), many(m)); }
  }
};

// Etat de la partie. Il est dans DuoState : le retour en arriere du reseau le sauve et le relit avec la borne.
struct Match {
  enum Stage : uint8_t { NONE, ROUND, RESULT, OVER };
  // En images de la borne (60,6 par seconde).
  enum { RESULT_END = 170, LIMIT = 7272, BUMP = 14, FRIGHT = 0x3C0, BOARD = 241, DRAG = 8 };                // DRAG : sous la super-pastille de l'autre, on perd un pas sur huit
  static constexpr uint8_t NOBODY = 2;
  uint8_t mode = Rules::NORMAL, rounds = 0, ghosts = 0, stage = NONE;
  uint8_t round = 0, live = 0, wins[2] = {}, winner = NOBODY;     // winner : gagnant de la manche qui vient de finir
  uint8_t power = 0, slow = 0, bump[2] = {}, away[2] = {};        // power : joueur sous super-pastille + 1 ; away : direction du rebond
  uint16_t t = 0, clock = 0, timer = 0; uint8_t fruit = 0, start = 0;
  uint8_t hid[4] = {}; bool hidden = false;
  uint8_t board[128] = {};                                        // cases qui portent une pastille en debut de manche
  bool on() const { return stage != NONE; }
  bool versus() const { return on() && mode == Rules::VERSUS; }
  bool duel() const { return on() && mode == Rules::DUEL; }
  bool frozen() const { return stage == RESULT || stage == OVER; }
  bool last() const { return round + 1 >= rounds || (mode == Rules::DUEL && (wins[0] > rounds / 2 || wins[1] > rounds / 2)); }
  int hunter() const { return round & 1 ? 0 : 1; }                // versus : joueur qui dirige le fantome
  int level() const { return mode == Rules::VERSUS ? round / 2 : round; }
  int seconds() const { return clock >= LIMIT ? 0 : (LIMIT - clock) * 33 / 2000 + 1; }
};

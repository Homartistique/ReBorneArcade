// Deux Pac-Man en meme temps. La borne n'en gere qu'un : on fait tourner deux fois ses propres routines (deplacement,
// contact avec les fantomes) en echangeant les variables de Pac-Man entre les deux passages.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "match.h"
#include "pord.h"

struct DuoState {
  static constexpr int N = 24;
  uint8_t other[N] = {};            // variables du Pac-Man qui n'est pas en memoire
  uint8_t in[2] = {};               // directions des joueurs : 1 haut, 2 gauche, 4 droite, 8 bas
  uint8_t before[2] = {};           // position avant le deplacement
  bool on = false, swapped = false, fresh = false;
  uint8_t beat = 0;                  // sons : quarts de pas restants, voir Duo::den
  struct Pop { uint8_t y, x, shape, color, left; } pop = {}; // points d'un fantome mange, affiches sans arreter le jeu
  uint8_t pass = 0;                  // intermede : joueurs qui veulent le passer, un bit chacun
  Pord pord;                         // niveau cache
  Match match;                       // versus et Pastille Royale
  struct Shown { uint8_t y, x, shape; bool on; } shown[2] = {}; // sprites a afficher, avec le meme retard d'une image que la borne
};

struct Duo {
  DuoState s;
  namco_t* m = nullptr;
  int spot[2][2] = {};                                 // ou chaque joueur vient d'etre dessine
  static constexpr uint8_t GREEN = 0x20, FIRST = 0x40; // marques des pixels du joueur 2 et du joueur 1

  // La borne fait avancer ses sons une fois par image. Quand le jeu tourne a 75 ou 125 %, on les fait avancer den quarts
  // d'image plus ou moins souvent (3, 4 ou 5) pour que les bruits gardent leur duree. hush : image passee en avance rapide.
  int den = 4; bool hush = false;
  static void soundPatch(uint8_t* r) {
    static const uint8_t call[] = {0xCD,0xE0,0x0F, 0,0,0};
    static const uint8_t loop[] = {0x32,0xE4,0x50, 0x3A,0xF8,0x4D, 0xA7, 0xC8, 0x3D, 0x32,0xF8,0x4D, 0xCD,0x0C,0x2D, 0xCD,0xC1,0x2C, 0x18,0xEF};
    memcpy(r + 0x01B9, call, sizeof call); memcpy(r + 0x0FE0, loop, sizeof loop);
  }

  uint8_t& ram(int a) { return m->main_ram[a - 0x4C00]; }
  // position, case, vecteurs, orientations, motifs de vitesse, pause apres une pastille, tunnel
  static const uint16_t* vars() {
    static const uint16_t v[DuoState::N] = {0x4D08,0x4D09,0x4D39,0x4D3A,0x4D12,0x4D13,0x4D1C,0x4D1D,0x4D26,0x4D27,0x4D30,0x4D3C,
      0x4D46,0x4D47,0x4D48,0x4D49,0x4D4A,0x4D4B,0x4D4C,0x4D4D,0x4D9D,0x4D9E,0x4DBF,0x4DB5};
    return v;
  }
  static uint8_t stick(uint8_t d) { return d & 15; }   // memes bits que IN0

  void attach(namco_t* sys) { m = sys; m->trap = [](void* u, int n) { ((Duo*)u)->trap(n); }; m->trap_user = this; }

  // A appeler apres Game::setEasy, qui remet la ROM d'origine.
  void enable(bool on) {
    s = DuoState{}; s.on = on; m->pac_tag = 0; m->hide_pac = false; if (!on) return;
    uint8_t* r = m->rom_cpu;
    auto put = [&](int at, std::initializer_list<int> b) { for (int v : b) r[at++] = (uint8_t)v; };
    // contact avec les fantomes : 171D et 1789 pour chacun
    put(0x1039, {0xCD,0x90,0x0F, 0,0,0});
    put(0x0F90, {0x32,0xE7,0x50, 0xCD,0x1D,0x17, 0xCD,0x89,0x17, 0x3A,0xA4,0x4D, 0xA7, 0xC0,
                 0x32,0xE5,0x50, 0xCD,0x1D,0x17, 0xCD,0x89,0x17, 0x32,0xE6,0x50, 0xC9});
    // deplacement : 1806 pour chacun
    put(0x1044, {0xCD,0xB0,0x0F});
    put(0x0FB0, {0x32,0xE0,0x50, 0xCD,0x06,0x18, 0x32,0xE1,0x50, 0xCD,0x06,0x18, 0x32,0xE2,0x50, 0xC9});
    // points : comptes tout de suite, pour celui qui vient de manger, au lieu de passer par la file d'attente
    put(0x19B5, {0xCD,0xC4,0x0F}); put(0x19F3, {0xCD,0xC4,0x0F});
    put(0x0FC4, {0xF5,0xC5,0xD5,0xE5, 0x41, 0xCD,0x5A,0x2A, 0xE1,0xD1,0xC1,0xF1, 0xC9});
    // debut de manche : places de depart
    put(0x260B, {0xCD,0xD4,0x0F});
    put(0x0FD4, {0x22,0xD2,0x4D, 0x32,0xE3,0x50, 0xC9});
    // les fantomes visent la case choisie par aim(), en 4DE0 + 4 x fantome
    put(0x275D, {0xE0}); put(0x2790, {0xE4}); put(0x2793, {0xE6}); put(0x27D1, {0xE8}); put(0x27D4, {0xEA}); put(0x2815, {0xEC}); put(0x282C, {0xEC});
    // score du joueur 2 et « 2UP » toujours affiches
    put(0x2B05, {0x18}); put(0x0365, {0xCC,0x76,0x03});
  }

  void swap() { const uint16_t* v = vars(); for (int i = 0; i < DuoState::N; i++) { uint8_t t = ram(v[i]); ram(v[i]) = s.other[i]; s.other[i] = t; } s.swapped = !s.swapped; }
  void use(bool second) { if (s.swapped != second) swap(); const Match& k = s.match; m->in0 = (m->in0 & 0xF0) | (k.duel() && k.bump[second] ? k.away[second] : stick(s.in[owner(second)])); }
  // Un des deux joueurs dirige un fantome (personnage 1) : versus, ou F10 en ligne.
  bool pord() const { return s.pord.round() || s.match.versus(); }
  int owner(int entity) const { return pord() ? (entity ? s.pord.who : !s.pord.who) : entity; }   // joueur qui dirige ce personnage
  int entity(int player) const { return pord() ? player == s.pord.who : player; }                // personnage de ce joueur
  void mark() { s.before[0] = ram(0x4D08); s.before[1] = ram(0x4D09); }

  // Les deux Pac-Man se bloquent : un pas qui rapproche a moins de 12 pixels est annule.
  static int gap(int ay, int ax, const uint8_t* o) { return abs(ay - o[0]) + abs(ax - o[1]); }
  bool collide() {
    int y = ram(0x4D08), x = ram(0x4D09), oy = s.before[0], ox = s.before[1];
    if (y == oy && x == ox) return false;
    if (abs(y - s.other[0]) >= 12 || abs(x - s.other[1]) >= 12 || gap(y, x, s.other) >= gap(oy, ox, s.other)) return false;
    ram(0x4D08) = (uint8_t)oy; ram(0x4D09) = (uint8_t)ox; ram(0x4D39) = (uint8_t)((oy >> 3) + 0x20); ram(0x4D3A) = (uint8_t)((ox >> 3) + 0x1E); return true;
  }

  void trap(int n) {
    if (n == 4) { int k = 0; if (!hush) { s.beat += 4; k = s.beat / den; s.beat %= den; } ram(0x4DF8) = (uint8_t)k; return; }
    if (!s.on) return;
    if (s.match.duel() && n != 3) { fight(n); return; }
    if (n == 7) n = 0;
    if (pord() && n != 3) { hunt(n); return; }
    if (n == 0) { use(false); ram(0x4E09) = 0; if (s.fresh) refresh(); mark(); }
    else if (n == 1 || n == 5) { collide(); use(true); ram(0x4E09) = 1; mark(); }
    else if (n == 2 || n == 6) {
      collide(); ram(0x4E09) = 0;
      // un contact du joueur 2 : on laisse ses variables en place le temps de l'animation d'origine
      if (!ram(0x4DA4) && !ram(0x4DA5)) use(false);
      aim();
    } else if (n == 3) {
      s.swapped = false; ram(0x4E09) = 0;
      const bool p = pord(); place(START, p ? 0x80 : 0x94, 2, 0x00, 0x01); const uint16_t* v = vars(); uint8_t one[DuoState::N]; for (int i = 0; i < DuoState::N; i++) one[i] = ram(v[i]);
      if (p) place(HOME, 0x94, 2, 0x00, 0x01); else place(START, 0x6C, 0, 0x00, 0xFF); for (int i = 0; i < DuoState::N; i++) { s.other[i] = ram(v[i]); ram(v[i]) = one[i]; }
      s.fresh = true;
    }
  }
  static constexpr int START = 0xC4, HOME = 0x64; // rangee de depart des joueurs, et celle au-dessus de la maison
  void place(int y, int x, int dir, int vy, int vx) {
    ram(0x4D08) = (uint8_t)y; ram(0x4D09) = (uint8_t)x; ram(0x4D39) = ram(0x4D12) = (uint8_t)((y >> 3) + 0x20); ram(0x4D3A) = ram(0x4D13) = (uint8_t)((x >> 3) + 0x1E);
    ram(0x4D1C) = ram(0x4D26) = (uint8_t)vy; ram(0x4D1D) = ram(0x4D27) = (uint8_t)vx; ram(0x4D30) = ram(0x4D3C) = (uint8_t)dir;
  }
  // Les vitesses du niveau sont chargees apres le placement : le joueur 2 les recopie au premier pas.
  void refresh() { const uint16_t* v = vars(); for (int i = 12; i < DuoState::N; i++) s.other[i] = ram(v[i]); s.fresh = false; }

  // Chaque fantome poursuit le Pac-Man le plus proche de lui.
  void aim() {
    if (!s.on) return;
    bool playing = ram(0x4E04) < 0x1E && !pord();
    for (int g = 0; g < 4; g++) {
      int y = ram(0x4D0A + 2 * g), x = ram(0x4D0B + 2 * g), t = 0x4DE0 + 4 * g;
      int here = abs(y - ram(0x4D39)) + abs(x - ram(0x4D3A)), there = abs(y - s.other[2]) + abs(x - s.other[3]);
      bool o = playing && (there < here || (there == here && !s.swapped && (g & 1)) || (there == here && s.swapped && !(g & 1)));
      ram(t) = o ? s.other[2] : ram(0x4D39); ram(t + 1) = o ? s.other[3] : ram(0x4D3A);
      ram(t + 2) = o ? s.other[6] : ram(0x4D1C); ram(t + 3) = o ? s.other[7] : ram(0x4D1D);
    }
  }

  // ---- un joueur dirige un fantome
  uint8_t under[9] = {}, bonus = 0, still[DuoState::N] = {}; int cells[9] = {}, covered = 0;
  void cover() {
    const int y = ram(0x4D39), x = ram(0x4D3A); covered = 0;
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { const int a = (x + i - 0x20) * 32 + y + j - 0x20 + 0x40; if (a < 0x40 || a >= 0x3C0) continue; uint8_t& c = m->video_ram[a]; if (c == 0x10 || c == 0x14) { cells[covered] = a; under[covered++] = c; c = 0x40; } }
    bonus = ram(0x4DD4); ram(0x4DD4) = 0;
  }
  void uncover() { while (covered) { covered--; m->video_ram[cells[covered]] = under[covered]; } ram(0x4DD4) = bonus; }
  void hunt(int n) {
    Pord& p = s.pord; const uint16_t* v = vars();
    if (n == 0) { use(false); ram(0x4E09) = (uint8_t)owner(0); if (s.fresh) refresh(); banish(); }
    else if (n == 1) {
      use(true); cover(); p.half ^= 1; for (int i = 0; i < DuoState::N; i++) still[i] = ram(v[i]);
    } else if (n == 2) {
      if (p.away || (p.scared && p.half)) for (int i = 0; i < DuoState::N; i++) ram(v[i]) = still[i];
      uncover(); use(false); ram(0x4E09) = 0; aim(); banish();
    } else if (n == 6) { ram(0x4E09) = 0; meet(); }
  }
  int kept() const { return s.match.on() ? (1 << s.match.ghosts) - 1 : s.pord.keep; } // fantomes de la borne en jeu
  void banish() {
    if (!(pord() || s.match.duel()) || ram(0x4E04) != 3) return;
    for (int g = 0; g < 4; g++) if (!(kept() >> g & 1)) {
      ram(0x4D00 + 2 * g) = ram(0x4D01 + 2 * g) = 0; ram(0x4DA0 + g) = 1; ram(0x4DAC + g) = 0;
      for (int a : {0x4D0A, 0x4D31}) { ram(a + 2 * g) = 0x2F; ram(a + 1 + 2 * g) = 0x2E; }
    }
  }
  void meet() {
    Pord& p = s.pord; const uint16_t left = (uint16_t)(ram(0x4DCB) | ram(0x4DCC) << 8);
    if (!ram(0x4DA6)) p.scared = 0; else if (left > p.fear && !p.away) p.scared = 1;
    p.fear = ram(0x4DA6) ? left : 0;
    if (p.away || ram(0x4DA4) || ram(0x4DA5)) return;
    const bool same = ram(0x4D39) == s.other[2] && ram(0x4D3A) == s.other[3], close = abs(ram(0x4D08) - s.other[0]) < 5 && abs(ram(0x4D09) - s.other[1]) < 5;
    if (!same && !close) return;
    if (!p.scared) { ram(0x4DA4) = ram(0x4DA5) = 1; return; }
    p.scared = 0; p.away = Pord::AWAY; ram(0x4EBC) |= 8; if (s.match.versus()) points(owner(0), 4); use(true); place(HOME, 0x94, 2, 0x00, 0x01); use(false);
  }
  // Points en centaines, dans le score BCD de la borne ; ils s'affichent avec la pastille suivante.
  void points(int player, int hundreds) { for (int i = 1; i < 3 && hundreds; i++) { uint8_t& b = ram(0x4E80 + 4 * player + i); int v = (b >> 4) * 10 + (b & 15) + hundreds; hundreds = v / 100; b = (uint8_t)(v / 10 % 10 << 4 | v % 10); } }

  // ---- Pastille Royale : une seule super-pastille. Celui qui la prend devient geant et peut manger l'autre et les fantomes.
  int left() { return ram(0x4DA6) ? ram(0x4DCB) | ram(0x4DCC) << 8 : 0; }
  bool weak(int e) const { return s.match.power && s.match.power != e + 1; }
  void watch() { s.match.timer = (uint16_t)left(); s.match.fruit = ram(0x4DD2); }
  // Apres le deplacement du joueur e : vient-il de prendre la super-pastille, ou le fruit qui remplit le labyrinthe ?
  void took(int e) { Match& k = s.match; if (left() > k.timer) k.power = (uint8_t)(e + 1); if (k.fruit && !ram(0x4DD2)) refill(); }
  // Sans la super-pastille, on traverse les fantomes bleus : le joueur est cache pendant que la borne cherche les contacts.
  void hide(int e) {
    Match& k = s.match; k.hidden = false; if (!weak(e) || !ram(0x4DA6)) return;
    for (int g = 0; g < 4; g++) if (!ram(0x4DA7 + g) && !ram(0x4DAC + g) && ram(0x4D31 + 2 * g) == ram(0x4D39) && ram(0x4D32 + 2 * g) == ram(0x4D3A)) return;
    static const uint16_t v[4] = {0x4D08, 0x4D09, 0x4D39, 0x4D3A}; for (int i = 0; i < 4; i++) { k.hid[i] = ram(v[i]); ram(v[i]) = 0xF8; } k.hidden = true;
  }
  void unhide() { Match& k = s.match; if (!k.hidden) return; k.hidden = false; static const uint16_t v[4] = {0x4D08, 0x4D09, 0x4D39, 0x4D3A}; for (int i = 0; i < 4; i++) ram(v[i]) = k.hid[i]; }
  // Le joueur sans pouvoir perd un pas sur huit.
  bool drag(int e) const { return weak(e) && !s.match.slow; }
  void brake(int e) { if (!drag(e)) return; const uint16_t* v = vars(); cover(); for (int i = 0; i < DuoState::N; i++) still[i] = ram(v[i]); }
  void release(int e) { if (!drag(e)) return; const uint16_t* v = vars(); for (int i = 0; i < DuoState::N; i++) ram(v[i]) = still[i]; uncover(); }
  void fight(int n) {
    Match& k = s.match;
    if (n == 7) { use(false); ram(0x4E09) = 0; if (!ram(0x4DA6)) k.power = 0; hide(0); }
    else if (n == 5) { unhide(); use(true); ram(0x4E09) = 1; hide(1); }
    else if (n == 6) { unhide(); ram(0x4E09) = 0; if (!ram(0x4DA4) && !ram(0x4DA5)) { use(false); touch(); } aim(); }
    else if (n == 0) { use(false); ram(0x4E09) = 0; if (s.fresh) refresh(); banish(); k.slow = (k.slow + 1) % Match::DRAG; mark(); watch(); brake(0); }
    else if (n == 1) { release(0); took(0); if (!k.power && collide()) bounce(); use(true); ram(0x4E09) = 1; mark(); watch(); brake(1); }
    else if (n == 2) { release(1); took(1); if (!k.power && collide()) bounce(); use(false); ram(0x4E09) = 0; aim(); banish(); }
  }
  // Le geant touche l'autre joueur : la borne joue sa mort habituelle, avec les variables de la victime.
  void touch() {
    if (!s.match.power || abs(ram(0x4D08) - s.other[0]) >= 11 || abs(ram(0x4D09) - s.other[1]) >= 11) return;
    use(s.match.power == 1); ram(0x4DA4) = ram(0x4DA5) = 1;
  }
  // Deux joueurs de meme force se cognent : chacun repart en arriere un instant.
  void bounce() {
    Match& k = s.match; const int e = s.swapped, dy = ram(0x4D08) - s.other[0], dx = ram(0x4D09) - s.other[1]; const bool tall = abs(dy) > abs(dx);
    k.away[e] = tall ? (dy < 0 ? 1 : 8) : (dx > 0 ? 2 : 4); k.away[!e] = tall ? (dy < 0 ? 8 : 1) : (dx > 0 ? 4 : 2); k.bump[0] = k.bump[1] = Match::BUMP; ram(0x4EBC) |= 4;
  }
  // Labyrinthe plein, avec une super-pastille a une des quatre places.
  static const uint16_t* corners() { static const uint16_t c[4] = {0x64, 0x78, 0x384, 0x398}; return c; }
  void refill() {
    Match& k = s.match; uint32_t h = (ram(0x4DC9) | ram(0x4DCA) << 8) * 2654435761u ^ (uint32_t)(k.clock + 7919 * k.round) * 40503u; h ^= h >> 15;
    for (int i = 0; i < 0x400; i++) if (k.board[i >> 3] >> (i & 7) & 1) m->video_ram[i] = 0x10;
    for (int i = 0; i < 4; i++) m->video_ram[corners()[i]] = i == (int)(h >> 7 & 3) ? 0x14 : 0x40;
    ram(0x4E0E) = ram(0x4E0C) = ram(0x4E0D) = 0;
  }
  void deal() { Match& k = s.match; memset(k.board, 0, sizeof k.board); for (int i = 0x40; i < 0x3C0; i++) if (m->video_ram[i] == 0x10) k.board[i >> 3] |= 1 << (i & 7); refill(); }
  // Double la taille du personnage e, retrouve dans l'image par sa marque.
  void enlarge(int e) {
    const int mark = e ? GREEN : FIRST, W = NAMCO_FRAMEBUFFER_WIDTH; int a0 = 1 << 20, a1 = -1, b0 = 1 << 20, b1 = -1;
    for (int a = 0; a < 224; a++) for (int b = 0; b < 288; b++) if (m->fb[a * W + b] & mark) { if (a < a0) a0 = a; if (a > a1) a1 = a; if (b < b0) b0 = b; if (b > b1) b1 = b; }
    if (a1 < 0 || a1 - a0 > 15 || b1 - b0 > 15) return;
    uint8_t cut[16][16] = {}; const int h = a1 - a0 + 1, w = b1 - b0 + 1; for (int a = 0; a < h; a++) for (int b = 0; b < w; b++) { uint8_t f = m->fb[(a0 + a) * W + b0 + b]; if (f & mark) cut[a][b] = f; }
    for (int a = 0; a < 2 * h; a++) for (int b = 0; b < 2 * w; b++) { const int A = a0 - h / 2 + a, B = b0 - w / 2 + b; if (cut[a / 2][b / 2] && A >= 0 && A < 224 && B >= 0 && B < 288) m->fb[A * W + B] = cut[a / 2][b / 2]; }
  }
  void drawPord(int y, int x) {
    const Pord& p = s.pord; const int dir = s.swapped ? ram(0x4D30) : s.other[10], step = ram(0x4DC0) & 1; const uint8_t X = (uint8_t)(x + 7), Y = (uint8_t)(8 - y);
    if (p.away) { if (p.away > 60 || p.away & 4) namco_draw_sprite(m, X, Y, (uint8_t)((0x20 + 2 * (dir & 3)) << 2), 0x19, 0); }
    else if (p.scared) namco_draw_sprite(m, X, Y, (uint8_t)((0x1C + step) << 2), p.fear < 0x100 && p.fear & 0x20 ? 0x12 : 0x11, 0);
    else namco_draw_sprite(m, X, Y, (uint8_t)((0x20 + 2 * (dir & 3) + step) << 2), 1, GREEN);
  }

  // Choix du sprite, comme la ROM (168C a 171C) : dir 0 droite, 1 bas, 2 gauche, 3 haut. Bits 0-1 : retournements.
  static uint8_t shape(int y, int x, int dir) {
    static const uint8_t code[4][4] = {{0x2E, 0x2C, 0x2E, 0x30}, {0x30, 0x2F, 0x2D, 0x2F}, {0x30, 0x2E, 0x2C, 0x2E}, {0x2F, 0x2D, 0x2F, 0x30}};
    int q = ((dir & 1 ? y : x) >> 1) & 3, flip = dir == 2 ? 2 : dir == 3 && q != 3 ? 1 : 0;
    return (uint8_t)(code[dir & 3][q] << 2 | flip);
  }
  bool special() { return ram(0x4DA4) || ram(0x4DA5) || ram(0x4C0B) != 9; }
  bool eating() { return ram(0x4E00) == 3 && ram(0x4E04) == 3 && !ram(0x4DA5) && special(); }
  // Images de la borne a jouer pour une image affichee : les attentes autour d'une mort sont raccourcies, pas son animation.
  int hurry() {
    if (ram(0x4E00) != 3) return 1; int st = ram(0x4E04), d = ram(0x4DA5), c = ram(0x4DC5) | ram(0x4DC6) << 8;
    return st == 3 && ((d >= 1 && d <= 5) || (d == 16 && c > 366)) ? 5 : st == 10 ? 3 : 1;
  }
  // Pendant l'arret d'origine, la borne remplace le fantome mange par ses points (sprites 28 a 2B).
  void capture() {
    int g = ram(0x4DA4); if (g < 1 || g > 4) return;
    for (int i = 0x4C02; i < 0x4C0E; i += 2) { int code = ram(i) & 0x3F; if (code >= 0x28 && code <= 0x2B && ram(i + 1)) s.pop = {ram(0x4CFE + 2 * g), ram(0x4CFF + 2 * g), (uint8_t)(code << 2), ram(i + 1), 50}; }
  }
  // Avant chaque image : ce que la borne va afficher correspond a l'etat actuel.
  void prepare() {
    int st = ram(0x4E04); bool scene = ram(0x4E00) != 3 || st >= 0x1E, special = this->special();
    m->pac_tag = s.swapped ? GREEN : FIRST; m->hide_pac = !scene && !special;
    for (int p = 0; p < 2; p++) {
      bool here = p == s.swapped; auto at = [&](int i) { return here ? ram(vars()[i]) : s.other[i]; };
      auto& h = s.shown[p]; h.y = at(0); h.x = at(1); h.shape = shape(h.y, h.x, at(10));
      h.on = !scene && ram(0x4D08) && h.y && (!special || (!here && ram(0x4DA5) < 5));
    }
  }
  // remote : joueur distant, decale de (dy, dx) pour lisser les corrections du reseau
  void draw(int remote = -1, int dy = 0, int dx = 0) {
    if (!s.on || s.pord.stage == Pord::INTRO) return;
    if (remote >= 0) remote = entity(remote);
    if (s.pop.left) namco_draw_sprite(m, (uint8_t)(s.pop.x + 7), (uint8_t)(8 - s.pop.y), s.pop.shape, s.pop.color, 0);
    for (int p = 1; p >= 0; p--) if (s.shown[p].on) { auto& h = s.shown[p]; int y = h.y + (p == remote ? dy : 0), x = h.x + (p == remote ? dx : 0); if (p && pord()) drawPord(y, x); else namco_draw_sprite(m, (uint8_t)(x + 7), (uint8_t)(8 - y), h.shape, 9, p ? GREEN : FIRST); spot[p][0] = x; spot[p][1] = y; }
    if (s.match.power && !special()) enlarge(s.match.power - 1);
  }
};

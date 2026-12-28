// Menu de depart, dessine avec les lettres et le Pac-Man de la ROM ouverte. Image portrait 224x288.
#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include "lang.h"
#include "online.h"
#include "fruits.h"
#include "progress.h"
#include "ring.h"

struct Menu {
  uint32_t* img = nullptr; const namco_t* m = nullptr;
  std::wstring name = L"PLAYER";
  enum Screen { MAIN, SOLO, CHOICE, LINK, COLOR, MODES, END, RECORD, PROFILE };
  int easy = 0, speed = 1, mode = 0;            // mode : 0 solo, 1 a deux sur ce PC, 2 en ligne, 3 profil
  Rules duo;                                    // a deux sur ce PC : mode de jeu et reglages
  Screen screen = MAIN; int join = 0, ends[2] = {};
  double t = 0;
  static constexpr uint32_t YELLOW = 0xFFFF00, WHITE = 0xDEDEDE, BLUE = 0x5151FF, ORANGE = 0xFFB851, CYAN = 0x00FFDE, PINK = 0xFFB8DE, GREY = 0x9090AA, GREEN = 0x5AFF5A, EYE = 0xDEDEFE; // EYE : blanc des yeux, garde aussi en mode clair
  // Couleurs des joueurs, choisies pour ne pas ressembler a un fantome.
  static constexpr int COLORS = Online::COLORS;
  static uint32_t rgb(int c) { static const uint32_t v[COLORS] = {GREEN, 0x4DA0FF, 0xB070FF, 0xFF4FA8, 0xF4F4F4, 0xC8803C, YELLOW}; return v[c % COLORS]; }
  static const wchar_t* colorName(int c) { static const wchar_t* const v[COLORS] = {L"VERT", L"BLEU", L"VIOLET", L"ROSE", L"BLANC", L"BRONZE", L"JAUNE"}; return tr(v[c % COLORS]); }
  int color = 0, first = 6; bool mute = false; std::wstring pads[2] = {L"Z Q S D", L"← ↑ ↓ →"}; // touches de chaque joueur, a deux
  // arrows : a deux, le joueur 1 prend les fleches au lieu de ZQSD
  // Zones cliquables, notees pendant le dessin. PLACE : entree du menu ; RULE : ligne*2+sens ; KEY : touche equivalente ; JOIN, COLOR, GAME et LEVEL : numero.
  enum Act { NONE, KEY, JOIN, COLOUR, GAME, IP, NAME, RULE, PLACE, LEVEL };
  struct Zone { int x, y, w, h; Act act; int arg; };
  std::vector<Zone> zones; Zone hover{0, 0, 0, 0, NONE, 0};
  uint32_t pickId = 0; std::string typed;       // partie locale choisie, adresse IP tapee
  Zone at(int x, int y) const { for (auto& z : zones) if (x >= z.x && x < z.x + z.w && y >= z.y && y < z.y + z.h) return z; return {0, 0, 0, 0, NONE, 0}; }
  bool over(Act a, int arg) const { return hover.act == a && hover.arg == arg; }
  void zone(int x, int y, int w, int h, Act a, int arg) { zones.push_back({x, y, w, h, a, arg}); }
  // Texte cliquable centre ; il blanchit sous la souris.
  void button(const std::wstring& s, int y, uint32_t c, int vk, bool show = true) { int w = 8 * (int)s.size(); zone((224 - w) / 2 - 4, y - 3, w + 8, 13, KEY, vk); bool h = over(KEY, vk); if (show || h) centre(s, y, h ? WHITE : c); }

  static double factorOf(int v) { return v == 0 ? .75 : v == 2 ? 1.25 : 1; }
  double factor() const { return factorOf(speed); }
  int lift = 0; uint32_t clear = 0;             // decalage et transparence (octet haut) de ce qui se dessine : apparitions
  int roof = 0, ground = 288;                   // rien ne se dessine hors de ces lignes : listes qui defilent
  int ox = 0, oy = 0; bool twice = false;       // lettres deux fois plus grandes, a partir de ox, oy
  void px(int x, int y, uint32_t c) { if (twice) { twice = false; for (int i = 0; i < 4; i++) px(2 * x - ox + (i & 1), 2 * y - oy + (i >> 1), c); twice = true; return; } y += lift; if (x >= 0 && x < 224 && y >= roof && y < ground) img[y * 224 + x] = c | clear; }
  // pixel (0..3) d'un bloc de 8x4 de la ROM graphique, coordonnees de l'ecran couche
  static int bits(const uint8_t* p, int x, int y) { int b = p[y]; return ((b >> (7 - x) & 1) << 1) | (b >> (3 - x) & 1); }
  int tilePx(int code, int px, int py) const { int x = py, y = 7 - px; return bits(m->rom_gfx + code * 16 + (x < 4 ? 8 : 0), x & 3, y); }
  int spritePx(int code, int px, int py) const {
    static const int off[2][4] = {{8, 16, 24, 0}, {40, 48, 56, 32}};
    int x = py, y = 15 - px; return bits(m->rom_gfx + 0x1000 + code * 64 + off[y >> 3][x >> 2], x & 3, y & 7);
  }
  void tile(int code, int x, int y, uint32_t c) { for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) if (tilePx(code, i, j)) px(x + i, y + j, c); }
  void art(const char* const* a, int h, int x, int y, uint32_t c) { for (int j = 0; j < h; j++) for (int i = 0; a[j][i]; i++) if (a[j][i] == '#') px(x + i, y + j, c); }

  // La police de la borne n'a ni accent, ni virgule, ni deux-points, ni % : on les ajoute au point pres.
  void glyph(wchar_t w, int x, int y, uint32_t c) {
    static const char* const colon[] = {"", "  ##", "  ##", "", "  ##", "  ##"};
    static const char* const comma[] = {"", "", "", "", "", "  ##", "  ##", " ##"};
    static const char* const acute[] = {"    ##", "   ##"};
    static const char* const grave[] = {"  ##", "   ##"};
    static const char* const quote[] = {"  ##", "  ##", " ##"};
    static const char* const circ[] = {"  ###", " ## ##"};
    static const char* const dots[] = {" ## ##", " ## ##"};
    static const char* const tilde[] = {"  ## #", " # ##"};
    static const char* const plus[] = {"", "  ##", "  ##", "######", "  ##", "  ##"};
    static const char* const pct[] = {"##   ##", "##  ##", "   ##", "  ##", " ##", "##  ##", "#   ##"};
    static const char* const ask[] = {" #####", "##   ##", "    ###", "   ##", "   ##", "", "   ##"};
    static const char* const open[] = {"  ####", "  ##", "  ##", "  ##", "  ##", "  ##", "  ####"};
    static const char* const shut[] = {" ####", "   ##", "   ##", "   ##", "   ##", "   ##", " ####"};
    static const char* const up[] = {"   #", "  ###", " #####", "#######", "  ###", "  ###", "  ###"};
    static const char* const down[] = {"  ###", "  ###", "  ###", "#######", " #####", "  ###", "   #"};
    static const char* const left[] = {"   #", "  ##", " ######", "#######", " ######", "  ##", "   #"};
    static const char* const right[] = {"   #", "   ##", "######", "#######", "######", "   ##", "   #"};
    if (w >= L'A' && w <= L'Z') tile(0x41 + w - L'A', x, y, c);
    else if (w >= L'0' && w <= L'9') tile(0x30 + w - L'0', x, y, c);
    else switch (w) {
      case L'Ä': case L'Ö': case L'Ü': tile(w == L'Ä' ? 0x41 : w == L'Ö' ? 0x4F : 0x55, x, y, c); art(dots, 2, x, y - 3, c); break;
      case L'Á': case L'Í': case L'Ó': case L'Ú': tile(w == L'Á' ? 0x41 : w == L'Í' ? 0x49 : w == L'Ó' ? 0x4F : 0x55, x, y, c); art(acute, 2, x, y - 3, c); break;
      case L'Ì': case L'Ò': case L'Ù': tile(w == L'Ì' ? 0x49 : w == L'Ò' ? 0x4F : 0x55, x, y, c); art(grave, 2, x, y - 3, c); break;
      case L'Ñ': case L'Ã': case L'Õ': tile(w == L'Ñ' ? 0x4E : w == L'Ã' ? 0x41 : 0x4F, x, y, c); art(tilde, 2, x, y - 3, c); break;
      case L'Â': tile(0x41, x, y, c); art(circ, 2, x, y - 3, c); break;
      case L'¿': for (int j = 0; j < 7; j++) for (int i = 0; ask[6 - j][i]; i++) if (ask[6 - j][i] == '#') px(x + 7 - i, y + j, c); break;
      case L'¡': for (int j = 0; j < 7; j++) for (int i = 0; i < 8; i++) if (tilePx(0x5B, 7 - i, 6 - j)) px(x + i, y + j, c); break;
      case L'É': tile(0x45, x, y, c); art(acute, 2, x, y - 3, c); break;
      case L'Ô': tile(0x4F, x, y, c); art(circ, 2, x, y - 3, c); break;
      case L'À': tile(0x41, x, y, c); art(grave, 2, x, y - 3, c); break;
      case L'È': tile(0x45, x, y, c); art(grave, 2, x, y - 3, c); break;
      case L'Ê': tile(0x45, x, y, c); art(circ, 2, x, y - 3, c); break;
      case L'\'': art(quote, 3, x, y, c); break;
      case L'"': for (int j = 0; j < 3; j++) { px(x + 1, y + j, c); px(x + 2, y + j, c); px(x + 5, y + j, c); px(x + 6, y + j, c); } break;
      case L'Ç': tile(0x43, x, y, c); px(x + 3, y + 7, c); px(x + 2, y + 8, c); px(x + 3, y + 8, c); break;
      case L'?': art(ask, 7, x, y, c); break;
      case L'!': tile(0x5B, x, y, c); break;
      case L'-': tile(0x3B, x, y, c); break;
      case L'[': art(open, 7, x, y, c); break;
      case L']': art(shut, 7, x, y, c); break;
      case L'_': for (int i = 0; i < 7; i++) px(x + i, y + 6, c); break;
      case L'/': tile(0x3A, x, y, c); break;
      case L'.': tile(0x25, x, y, c); break;
      case L':': art(colon, 6, x, y, c); break;
      case L',': art(comma, 8, x, y, c); break;
      case L'+': art(plus, 6, x, y, c); break;
      case L'%': art(pct, 7, x, y, c); break;
      case L'↑': art(up, 7, x, y, c); break;
      case L'↓': art(down, 7, x, y, c); break;
      case L'←': art(left, 7, x, y, c); break;
      case L'→': art(right, 7, x, y, c); break;
    }
  }
#ifdef CHECK_TEXT
  std::vector<std::wstring> spilled; void fits(const std::wstring& s, int x) { if (x < 0 || x + 8 * (int)s.size() > 224) spilled.push_back(s); }
#else
  static void fits(const std::wstring&, int) {}
#endif
  void text(const std::wstring& s, int col, int y, uint32_t c) { fits(s, col * 8); for (size_t i = 0; i < s.size(); i++) glyph(s[i], (col + (int)i) * 8, y, c); }
  void big(const std::wstring& s, int x, int y, uint32_t c) { if (x + 16 * (int)s.size() > 224) fits(std::wstring(30, L'X'), 0); for (size_t i = 0; i < s.size(); i++) { ox = x + 16 * (int)i; oy = y; twice = true; glyph(s[i], ox, y, c); twice = false; } }
  void centre(const std::wstring& s, int y, uint32_t c) { int x = (224 - 8 * (int)s.size()) / 2; fits(s, x); for (size_t i = 0; i < s.size(); i++) glyph(s[i], x + 8 * (int)i, y, c); }

  // Pac-Man de la ROM (sprites 2C, 2E et 30), bouche tournee vers la droite.
  void pacman(int x, int y, uint32_t col = YELLOW, bool still = false) {
    static const int frame[4] = {0x2C, 0x2E, 0x2C, 0x30}; int code = still ? 0x2E : frame[(int)(t * 12) & 3], l = 0, r = 0;
    for (int j = 0; j < 16; j++) for (int i = 0; i < 8; i++) { l += spritePx(0x2C, i, j) != 0; r += spritePx(0x2C, 15 - i, j) != 0; }
    for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) if (spritePx(code, r > l ? 15 - i : i, j)) { px(x + i, y + j, col); int X = x + i, Y = y + j + lift; if (X >= 0 && X < 224 && Y >= roof && Y < ground) actor[Y * 224 + X] = 1; }
  }
  void setName(const std::wstring& raw) {
    std::wstring s; for (wchar_t c : raw) if ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'-' || c == L'.' || c == L' ') s += c; else if (c == L'_') s += L'-';
    if (s.size() > 26) s.resize(26);
    if (s.find_first_not_of(L" -.") != std::wstring::npos) name = s;
  }
  void move(int dRow, int dVal) {
    if (screen == CHOICE) { if (dRow || dVal) join ^= 1; return; }
    if (screen == MAIN) mode = (mode + dRow + dVal + 4) % 4;
  }
  bool blink() const { return (int)(t * 2.5) % 5 != 4; }
  static std::wstring wide(const std::string& u) { // UTF-8, deux octets au plus
    std::wstring w; for (size_t i = 0; i < u.size(); i++) { uint8_t c = u[i]; if (c >= 0xC0 && i + 1 < u.size()) w += (wchar_t)((c & 31) << 6 | (u[++i] & 63)); else w += (wchar_t)c; } return w;
  }
  void draw(uint32_t* out, const namco_t* sys, const Online& net) {
    img = out; m = sys; std::fill(img, img + 224 * 288, 0u); std::fill(actor, actor + 224 * 288, 0); zones.clear(); whole();
    if (screen == MAIN) main(); else if (screen == SOLO) alone(); else if (screen == CHOICE) choice(); else if (screen == LINK) link(net); else if (screen == COLOR) pick(net); else if (screen == MODES) modes(net); else if (screen == RECORD) record(); else if (screen == PROFILE) profile(); else end(net);
  }
  // ---- lancement : le bonjour s'ecrit lettre par lettre, monte, puis les choix arrivent un par un.
  double born = 0; static constexpr double WAIT = .45, LETTER = .06, READ = .55, RISE = .75, EACH = .11, COME = .4;
  std::wstring hello() const { return tr(L"BONJOUR, ") + name + L"!"; }
  double risen() const { return WAIT + LETTER * hello().size() + READ; }
  double landed() const { return risen() + RISE * .72; }
  bool opening() const { return screen == MAIN && born < landed() + 7 * EACH + COME; }
  void skip() { born = 1e3; }
  int letters() const { return (int)std::max(0., std::min((double)hello().size(), (born - WAIT) / LETTER)); }
  static double ease(double v) { v = std::max(0., std::min(1., v)); return v * v * v * (v * (v * 6 - 15) + 10); }
  // Prepare l'apparition du bloc i ; faux tant qu'il est invisible.
  bool part(int i) { double k = std::max(0., std::min(1., (born - landed() - i * EACH) / COME)), q = 1 - (1 - k) * (1 - k) * (1 - k); lift = (int)std::lround((1 - q) * 9); clear = (uint32_t)std::lround((1 - k) * 255) << 24; return k > 0; }
  // ---- pseudo : un clic dessus permet de le changer. Record : gris, ses caracteres defilent au hasard puis se fixent un par un.
  bool naming = false; std::wstring draft; int high[2] = {}, reached = 0; double rolled = 1e3; int rolledFor = -1;
  static constexpr size_t LONGEST = 16;
  void rename() { naming = true; draft = name.size() > LONGEST ? L"" : name; }
  static wchar_t letter(wchar_t c) { return (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'-' || c == L'.' || c == L' ' ? c : c == L'_' ? L'-' : 0; }
  static std::wstring roll(const std::wstring& s, double age) {
    std::wstring o = s; for (size_t i = 0; i < s.size(); i++) if (s[i] != L' ' && age < .30 + .065 * i) { uint32_t r = ((uint32_t)(age * 22) * 2654435761u) ^ ((uint32_t)i * 40503u + 977u) * 69069u; r ^= r >> 13; r = (r * 1274126177u) >> 16; o[i] = age < 0 ? L' ' : (wchar_t)(r % 36 < 26 ? L'A' + r % 36 : L'0' + r % 36 - 26); }
    return o;
  }
  void best(int y) {
    if (rolledFor != easy) { rolledFor = easy; rolled = t; }
    centre(roll(L"HIGH SCORE " + std::to_wstring(high[easy != 0]), t - rolled), y, GREY);
  }
  void whole() { lift = 0; clear = 0; }
  void greeting() {
    std::wstring s = hello(); const int hi = (int)wcslen(tr(L"BONJOUR, ")); int n = letters(); double k = ease((born - risen()) / RISE); bool two = s.size() > 27; int from = two ? 126 : 132, to = two ? 3 : 6;
    auto line = [&](const std::wstring& w, int first, int y) { int x = (224 - 8 * (int)w.size()) / 2; y += (int)std::lround(from + (to - from) * k); for (int i = 0; i < (int)w.size() && first + i < n; i++) glyph(w[i], x + 8 * i, y, over(NAME, 0) && i + first >= hi ? WHITE : YELLOW);
      int c = n - first; if (k <= 0 && c >= 0 && c <= (int)w.size() && (c < (int)w.size() || first + c == (int)s.size()) && std::fmod(born, .5) < .3) for (int j = 0; j < 7; j++) for (int i = 0; i < 2; i++) px(x + 8 * c + 1 + i, y + j, WHITE); };
    if (two) { line(s.substr(0, hi - 1), 0, 0); line(s.substr(hi), hi, 11); } else line(s, 0, 0);
    if (k >= 1) { int w = 8 * (int)name.size(); if (two) zone((224 - w - 8) / 2 - 4, to + 8, w + 8, 12, NAME, 0); else zone((224 - 8 * (int)s.size()) / 2 + 8 * hi - 4, to - 4, w + 8, 14, NAME, 0); }
  }

  // ---- bas du menu : la poursuite des intermedes, avec les sprites, couleurs et tailles de la borne.
  uint32_t colour(int attr, int p) const { int i = m->palette_cache[(attr << 2 | p) & 255]; uint32_t c = m->hw_colors[i & 31]; return (c & 255) << 16 | (c & 0xFF00) | (c >> 16 & 255); }
  uint8_t actor[224 * 288] = {}; // points dessines par un personnage : ils gardent leur couleur en mode clair
  void sprite(int code, int attr, double fx, int y, bool flip = false) {
    int x = (int)std::lround(fx); if (x <= -16 || x >= 224) return; uint32_t keep = clear;
    for (int i = 0; i < 16; i++) { int X = x + i, edge = std::min(X, 223 - X); if (edge < 0) continue; uint32_t e = edge < 14 ? (uint32_t)(255 - edge * 18) << 24 : 0; clear = std::max(keep, e);
      for (int j = 0; j < 16; j++) if (int p = spritePx(code, flip ? 15 - i : i, j)) if (uint32_t c = colour(attr, p)) { px(X, y + j, attr < 8 && (c & 0xC0C0C0) == 0xC0C0C0 ? EYE : c); int Y = y + j + lift; if (Y >= 0 && Y < 288) actor[Y * 224 + X] = 1; } }
    clear = keep;
  }
  void runner(double x, int y, bool left) { static const int f[4] = {0x30, 0x2E, 0x2C, 0x2E}; sprite(f[(int)std::floor(x / 2) & 3], 9, x, y, left); }
  void giant(double x, int y) { static const int f[4] = {0x10, 0x14, 0x18, 0x14}; int c = f[(int)std::floor(x / 4) & 3]; for (int i = 0; i < 4; i++) sprite(c + i, 0x16, x + (i & 1) * 16, y + (i >> 1) * 16); }
  void ghost(double x, int y, int attr, int dir) { sprite((dir == 2 ? 0x24 : 0x20) + ((int)(t * 7.5) & 1), attr, x, y); } // dir 0 droite, 2 gauche
  void scared(double x, int y) { sprite(0x1C + ((int)(t * 7.5) & 1), 0x11, x, y); }
  void scene(double u, int y) {
    static constexpr double A = 4.6, B = 8, C = 10.4; u = std::fmod(u, A + B + C); static const int team[4] = {1, 3, 5, 7};
    if (u < A) { runner(228 - 72 * u, y + 16, true); ghost(262 - 76 * u, y + 16, 1, 2); return; }
    u -= A;
    if (u < B) { // le geant rattrape le fantome bleu
      const double hit = 3.7, hold = .75, gx = -18 + 44 * hit, bx = gx - 24; if (u < hit) { scared(-18 + 44 * u, y + 16); giant(bx - 72 * (hit - u), y); }
      else if (u < hit + hold) sprite(0x28, 0x18, gx, y + 16); else giant(bx + 72 * (u - hit - hold), y);
      return;
    }
    u -= B; const double turn = 206 / 70.; // la bande entiere, puis la super-pastille
    if (u < turn) { if ((int)(u * 6) % 2 == 0) tile(0x14, 26, y + 20, colour(0x10, 1) ? colour(0x10, 1) : WHITE); runner(228 - 70 * u, y + 16, true); for (int i = 0; i < 4; i++) ghost(258 + 17 * i - 70 * u, y + 16, team[i], 2); return; }
    u -= turn; double run = u; int eaten = 0; const double stop = .55; double gap = -1; // temps de course, sans les arrets
    for (int i = 0; i < 4; i++) { double at = (18 + 17 * i) / 32.; if (run < at) break; if (run < at + stop) { run = at; gap = 1; eaten = i; break; } run -= stop; eaten = i + 1; }
    double px0 = 22 + 70 * run; for (int i = eaten + (gap > 0); i < 4; i++) scared(52 + 17 * i + 38 * run, y + 16);
    if (gap > 0) sprite(0x28 + eaten, 0x18, 52 + 17 * eaten + 38 * run, y + 16); else runner(px0, y + 16, false);
  }

  // Une ligne d'aide : la touche, puis ce qu'elle fait. key : touche envoyee par un clic, ou 0.
  void help(int y, const std::wstring& k, const wchar_t* v, int key = 0) { if (key) zone(28, y - 3, 188, 12, KEY, key); text(k, 4, y, WHITE); text(v, 13, y, key && over(KEY, key) ? WHITE : PINK); }
  const wchar_t* sound() const { return tr(mute ? L"SON COUPÉ" : L"SON"); }
  void main() {
    if (naming) { centre(tr(L"TON PSEUDO: ") + draft + (draft.size() < LONGEST ? blink() ? L"_" : L" " : L""), 6, WHITE); centre(tr(L"ENTRÉE POUR VALIDER"), 20, PINK); }
    else { greeting(); if (born < landed()) { rolled = t; rolledFor = easy; return; } if (part(0)) best(hello().size() > 27 ? 24 : 20); whole(); }
    // Quatre entrees en grandes lettres ; les options viennent sur l'ecran suivant.
    static const wchar_t* const what[4][2] = {{L"SOLO", L"UN JOUEUR"}, {L"MULTI", L"À DEUX SUR CE PC"}, {L"EN LIGNE", L"LOCAL OU INTERNET"}, {L"PROFIL", L"NIVEAUX, DÉMOS, STATS"}};
    for (int i = 0; i < 4; i++) if (part(i + 1)) {
      const int y = 40 + 32 * i; const bool on = mode == i; zone(8, y - 3, 208, 31, PLACE, i);
      big(tr(what[i][0]), 40, y, on ? YELLOW : GREY); text(tr(what[i][1]), 5, y + 19, on ? CYAN : GREY); if (on) pacman(14, y);
    }
    if (part(5)) {
      for (int x = 16; x < 208; x++) px(x, 171, BLUE);
      help(182, L"M", sound(), 'M'); help(196, L"F11", tr(L"PLEIN ÉCRAN"), 0x7A); help(210, tr(L"ÉCHAP"), tr(L"QUITTER"), 0x1B);
      button(tr(L"ENTRÉE POUR CHOISIR"), 274, YELLOW, 13, blink());
    }
    if (part(6)) { lift = 0; scene(born - landed() - 6 * EACH, 236); }
    whole(); if (opening()) zones.clear();
  }
  // ---- profil : niveaux finis et a finir, avec leur meilleur temps, et statistiques.
  Progress did; int level = 1; bool stats = false; Ring ring{Progress::LEVELS};  // level : niveau choisi dans la liste, toujours au milieu
  void fruit(const Fruit& f, int x, int y) {         // quatre cases : en haut a droite, en haut a gauche, en bas a droite, en bas a gauche
    const uint8_t* pal = &m->palette_cache[(m->pal_select << 8) | (m->clut_select << 7)] + (f.color & 31) * 4;
    for (int q = 0; q < 4; q++) for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) if (int v = tilePx(f.tile + q, i, j)) {
      const uint32_t c = m->hw_colors[pal[v] & 31], rgb = (c & 255) << 16 | (c & 0xFF00) | (c >> 16 & 255); if (rgb) { const int X = x + (q & 1 ? 0 : 8) + i, Y = y + (q & 2 ? 8 : 0) + j; px(X, Y, rgb); if (Y >= roof && Y < ground) actor[Y * 224 + X] = 1; }
    }
  }
  void ending(const std::wstring& s, int y, uint32_t c) { const int x = 216 - 8 * (int)s.size(); for (size_t i = 0; i < s.size(); i++) glyph(s[i], x + 8 * (int)i, y, c); } // texte cale a droite
  bool hasDemo() const { return did.demo[easy != 0][level]; }
  void profile() {
    static const wchar_t* const tab[2] = {L"NIVEAUX", L"STATS"};
    for (int i = 0; i < 2; i++) { const std::wstring s = tr(tab[i]); const int x = 56 + 112 * i - 4 * (int)s.size(); const bool on = stats == (i == 1), hot = over(KEY, 9) && !on; for (size_t k = 0; k < s.size(); k++) glyph(s[k], x + 8 * (int)k, 14, on ? YELLOW : hot ? WHITE : GREY); if (!on) zone(112 * i, 6, 112, 22, KEY, 9); for (int k = 0; k < 96; k++) px(8 + 112 * i + k, 27, on ? YELLOW : BLUE); }
    if (stats) statistics(); else levels();
    button(tr(L"ÉCHAP: RETOUR"), 275, GREY, 0x1B);
  }
  void levels() {
    enum { ROWS = 9, TOP = 66, STEP = 18 }; const bool e = easy != 0; const auto v = Fruit::all(m); const double place = ring.glide(level, t);
    line = -1; hardness(0, 36, e, true); centre(std::to_wstring(did.finished(e)) + L"/" + std::to_wstring(Progress::LEVELS - 1) + tr(L" FINIS"), 50, CYAN);
    const int base = (int)place, slide = (int)std::lround((place - base) * STEP), middle = TOP + STEP * (ROWS / 2); roof = TOP; ground = TOP + STEP * ROWS;
    for (int i = -ROWS / 2; i <= ROWS / 2 + 1; i++) {
      const int n = ring.wrap(base + i), y = middle + STEP * i - slide, y0 = std::max(y, roof), y1 = std::min(y + STEP, ground); if (y0 >= y1) continue; const bool on = n == level, can = did.open(e, n); const uint32_t ms = did.best[e][n], c = on ? YELLOW : over(LEVEL, n) ? WHITE : can ? ORANGE : GREY;
      zone(0, y0, 224, y1 - y0, LEVEL, n); if (n == 1) for (int x = 24; x < 216; x++) px(x, y - 2, BLUE);   // le tour de la liste
      fruit(Fruit::of(v, n), 28, y); const std::wstring s = std::to_wstring(n); for (size_t k = 0; k < s.size(); k++) glyph(s[k], 52 + 8 * (int)k, y + 4, c);
      if (ms) ending(Progress::text(ms, true), y + 4, on ? WHITE : CYAN); else ending(n == Progress::LEVELS ? L"BUG!" : can ? tr(L"À FAIRE") : L"- - -", y + 4, on ? WHITE : GREY);
    }
    roof = 0; ground = 288; pacman(4, middle);
    if (did.open(e, level)) button(tr(L"ENTRÉE POUR JOUER"), 238, YELLOW, 13, blink()); else centre(tr(L"FINIS CEUX D'AVANT"), 238, GREY);
    if (hasDemo()) button(tr(L"D: DÉMO DU RECORD"), 255, PINK, 'D');
  }
  void statistics() {
    const auto& n = did.count; const int s = n[Progress::SECONDS]; wchar_t time[24]; swprintf(time, 24, L"%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60); auto num = [](int v) { return std::to_wstring(v); };
    centre(tr(L"EN SOLO, SUR CE PC"), 38, CYAN); int y = 60; auto row = [&](const wchar_t* k, const std::wstring& v) { fits(std::wstring(wcslen(tr(k)) + v.size() + 3, L'X'), 0); text(tr(k), 1, y, PINK); ending(v, y, WHITE); y += 20; };
    row(L"PARTIES", num(n[Progress::GAMES])); row(L"TEMPS DE JEU", time); row(L"RECORD NORMALE", num(high[0])); row(L"RECORD FACILE", num(high[1])); row(L"NIVEAU ATTEINT", num(n[Progress::HIGHEST]));
    row(L"FANTÔMES MANGÉS", num(n[Progress::GHOSTS])); row(L"FRUITS MANGÉS", num(n[Progress::FRUITS])); row(L"PASTILLES", num(n[Progress::DOTS])); row(L"VIES PERDUES", num(n[Progress::LOST]));
  }
  // Une fleche cliquable, et une ligne de reglage : son nom, puis sa valeur entre deux fleches. live : on peut la changer.
  void arrow(int row, int d, int x, int y, bool can, bool live) { if (!can) return; const int id = row * 2 + (d > 0); if (live) zone(x - 5, y - 4, 18, 16, RULE, id); glyph(d < 0 ? L'←' : L'→', x, y, live && over(RULE, id) ? WHITE : line == row && live ? YELLOW : GREY); }
  void option(int i, int y, const wchar_t* label, const std::wstring& v, bool less, bool more, bool live) {
    const bool on = live && line == i; if (on) pacman(4, y - 4); text(tr(label), 3, y, on ? WHITE : ORANGE); if (wcslen(tr(label)) > 13) fits(std::wstring(30, L'X'), 0);
    if (live) { arrow(i, -1, 136, y, less, true); arrow(i, 1, 212, y, more, true); } const int x = 178 - 4 * (int)v.size(); for (size_t k = 0; k < v.size(); k++) glyph(v[k], x + 8 * (int)k, y, on ? YELLOW : WHITE);
  }
  void hardness(int i, int y, bool e, bool live) { option(i, y, L"DIFFICULTÉ", tr(e ? L"FACILE" : L"NORMALE"), !e, e, live); }
  void pace(int i, int y, int v, bool live) { option(i, y, L"VITESSE", v == 0 ? L"75%" : v == 2 ? L"125%" : L"100%", v > 0, v < 2, live); }
  static constexpr int ALONE = 2;               // nombre de reglages en solo
  void alone() {
    centre(tr(L"SOLO"), 24, YELLOW); hardness(0, 58, easy, true); text(easy ? tr(L"VIE TOUS LES 7500 PTS") : tr(L"COMME SUR LA BORNE"), 3, 72, CYAN); pace(1, 94, speed, true); best(122);
    for (int x = 16; x < 208; x++) px(x, 142, BLUE);
    help(154, L"← ↑ ↓ →", tr(L"DIRIGER")); help(168, tr(L"ESPACE"), tr(L"PAUSE")); help(182, L"M", sound(), 'M'); help(196, L"F11", tr(L"PLEIN ÉCRAN"), 0x7A);
    button(tr(L"ENTRÉE POUR JOUER"), 238, YELLOW, 13, blink()); button(tr(L"ÉCHAP: RETOUR"), 275, GREY, 0x1B);
  }
  void choice() {
    centre(tr(L"JOUER EN LIGNE"), 24, YELLOW);
    text(tr(L"CRÉER UNE PARTIE"), 6, 72, join ? GREY : YELLOW); text(tr(L"REJOINDRE UN AMI"), 6, 96, join ? YELLOW : GREY); pacman(24, join ? 92 : 68); zone(16, 64, 192, 24, JOIN, 0); zone(16, 88, 192, 24, JOIN, 1);
    centre(tr(L"VOUS JOUEZ ENSEMBLE"), 140, CYAN); centre(tr(L"SUR LA MÊME CARTE."), 153, CYAN); 
    centre(tr(L"LE CRÉATEUR CHOISIT"), 185, PINK); centre(tr(L"LE MODE ET LES RÉGLAGES."), 198, PINK);
    button(tr(L"ENTRÉE POUR CHOISIR"), 262, YELLOW, 13, blink()); button(tr(L"ÉCHAP: RETOUR"), 275, GREY, 0x1B);
  }
  void showCode(const std::string& c, int y) { if (c.size() != 39) return; std::wstring w = wide(c); centre(w.substr(0, 22), y, WHITE); centre(w.substr(23), y + 13, WHITE); }
  void link(const Online& net) {
    centre(net.me ? tr(L"REJOINDRE UN AMI") : tr(L"CRÉER UNE PARTIE"), 20, YELLOW);
    std::wstring status; uint32_t col = CYAN;
    if (net.state == Online::LOST) { centre(tr(wide(net.lost)), 120, ORANGE); button(tr(L"ÉCHAP: RETOUR"), 275, GREY, 0x1B); return; }
    if (net.me && net.state != Online::LINKING) { browse(net); return; }
    if (net.me && net.local) {
      centre(tr(L"CONNEXION À"), 110, CYAN); centre(wide(net.friendUser), 128, YELLOW); centre(L"[" + wide(net.friendMachine) + L"]", 144, YELLOW); if (blink()) centre(tr(L"UN INSTANT..."), 172, CYAN);
      button(tr(L"ÉCHAP: RETOUR"), 275, GREY, 0x1B); return;
    }
    if (!net.me) {
      centre(tr(L"SUR LE MÊME RÉSEAU:"), 38, ORANGE); centre(tr(L"TON AMI TE VOIT DÉJÀ"), 51, PINK); std::string ip = net.myIp(); if (!ip.empty()) centre(L"IP: " + wide(ip), 64, WHITE);
      centre(tr(L"PAR INTERNET:"), 86, ORANGE);
      if (net.code.empty()) centre(tr(L"UN INSTANT..."), 112, PINK);
      else {
        centre(tr(L"1. ENVOIE-LUI CE CODE,"), 99, PINK); centre(tr(L"IL EST DÉJÀ COPIÉ"), 112, PINK); showCode(net.code, 128);
        centre(tr(L"2. COPIE SA RÉPONSE,"), 160, PINK); button(tr(L"PUIS CTRL+V ICI"), 173, PINK, 'V');
      }
      status = net.state == Online::LINKING ? tr(L"CONNEXION...") : tr(L"EN ATTENTE DE TON AMI");
    } else {
      centre(tr(L"RENVOIE-LUI CE CODE,"), 48, ORANGE); centre(tr(L"IL EST DÉJÀ COPIÉ"), 61, PINK); showCode(net.code, 80);
      centre(tr(L"QUAND IL L'AURA COLLÉ,"), 118, PINK); centre(tr(L"LA PARTIE DÉMARRERA."), 131, PINK); status = tr(L"EN ATTENTE DE TON AMI");
    }
    if (!net.note.empty()) { status = tr(wide(net.note)); col = ORANGE; }
    if (blink() || col == ORANGE) centre(status, 194, col);
    if (net.strictNat) { centre(tr(L"TA CONNEXION EST STRICTE,"), 208, ORANGE); centre(tr(L"INTERNET PEUT ÉCHOUER."), 220, ORANGE); }
    if (!net.code.empty()) { centre(tr(L"CE CODE CONTIENT TON IP:"), 234, GREY); centre(tr(L"DONNE-LE JUSTE À TON AMI."), 246, GREY); button(tr(L"C: RECOPIER LE CODE"), 261, GREY, 'C'); }
    button(tr(L"ÉCHAP: RETOUR"), 275, GREY, 0x1B);
  }
  int picked(const Online& net) const { for (size_t i = 0; i < net.found.size(); i++) if (net.found[i].id == pickId) return (int)i; return 0; }
  // Parties du reseau local : "JOUEUR [PC]", adresse et reglages ; dessous, l'adresse IP a la main et le code pour internet.
  void browse(const Online& net) {
    static const int ROWS = 4; int n = (int)net.found.size(), sel = picked(net), first = std::max(0, std::min(sel - 1, n - ROWS));
    centre(tr(L"SUR TON RÉSEAU LOCAL:"), 38, ORANGE);
    for (int i = first; i < n && i < first + ROWS; i++) {
      auto& f = net.found[i]; int y = 56 + (i - first) * 27; bool on = i == sel; std::wstring pc = L" [" + wide(f.machine) + L"]", who = wide(f.user); if (who.size() + pc.size() > 28) who.resize(28 - pc.size());
      zone(0, y - 4, 224, 27, GAME, (int)f.id); uint32_t c = over(GAME, (int)f.id) ? WHITE : on ? YELLOW : GREY;
      centre(who + pc, y, c); std::wstring ip = wide(Online::ipText(f.at.ip)); centre((on ? L"→ " : L"") + ip + (f.easy ? tr(L" FACILE") : tr(L" NORMALE")), y + 11, on ? CYAN : GREY);
    }
    if (!n) { if (blink()) centre(tr(L"RECHERCHE..."), 66, CYAN); centre(tr(L"TON AMI DOIT ÊTRE DANS"), 96, PINK); centre(tr(L"\"CRÉER UNE PARTIE\"."), 109, PINK); centre(tr(L"SINON, TAPE SON IP."), 136, GREY); }
    else if (n > ROWS) centre(L"↑ ↓ " + std::to_wstring(sel + 1) + L"/" + std::to_wstring(n), 164, PINK);
    centre(L"IP: " + wide(typed) + (blink() ? L"_" : L" "), 180, typed.empty() ? GREY : WHITE);
    centre(tr(L"PAR INTERNET:"), 200, ORANGE); centre(tr(L"COPIE LE CODE DE TON AMI,"), 213, PINK); button(tr(L"PUIS CTRL+V ICI"), 226, PINK, 'V');
    if (net.searching()) centre(tr(L"RECHERCHE DE CETTE IP"), 244, CYAN); else if (!net.note.empty()) centre(tr(wide(net.note)), 244, ORANGE);
    if (n || !typed.empty()) button(tr(L"ENTRÉE POUR REJOINDRE"), 260, YELLOW, 13, blink());
    button(tr(L"ÉCHAP: RETOUR"), 275, GREY, 0x1B);
  }
  // Une rangee de Pac-Man de toutes les couleurs. taken : celle de l'autre joueur, impossible a prendre. who : joueur, ou -1 si le choix est fait.
  void palette(int y, int c, int taken, int who) {
    for (int i = 0; i < COLORS; i++) {
      int x = 14 + i * 30, id = std::max(0, who) * 8 + i; if (i == taken) clear = 200u << 24; pacman(x, y, rgb(i), i != c && !(who >= 0 && i != taken && over(COLOUR, id))); clear = 0; if (who >= 0 && i != taken) zone(x - 6, y - 6, 28, 28, COLOUR, id);
      if (i == c) for (int k = -4; k < 20; k++) { px(x + k, y - 5, WHITE); px(x + k, y + 20, WHITE); px(x - 5, y + k, WHITE); px(x + 20, y + k, WHITE); }
    }
  }
  static std::wstring cut(const std::wstring& s, size_t n) { return s.size() > n ? s.substr(0, n) : s; }
  void pick(const Online& net) {
    if (net.state == Online::OFF) {
      centre(tr(L"CHOISISSEZ VOS COULEURS"), 24, YELLOW);
      for (int p = 0; p < 2; p++) { int c = p ? color : first, y = 52 + p * 84; centre((p ? tr(L"JOUEUR 2: ") : tr(L"JOUEUR 1: ")) + std::wstring(colorName(c)), y, rgb(c)); palette(y + 20, c, p ? first : color, p); centre(pads[p], y + 50, PINK); }
      button(tr(L"ENTRÉE POUR JOUER"), 230, YELLOW, 13, blink()); button(tr(L"C: INVERSER LES TOUCHES"), 254, GREY, 'C'); button(tr(L"ÉCHAP: RETOUR"), 275, GREY, 0x1B); return;
    }
    int me = net.me, mine = net.col[me], other = net.col[!me]; std::wstring pal = wide(net.friendUser); if (pal.empty()) pal = tr(L"TON AMI");
    centre(tr(L"CHOISIS TA COULEUR"), 24, YELLOW); palette(52, mine, other, net.ready ? -1 : me); centre(colorName(mine), 86, rgb(mine));
    for (int x = 16; x < 208; x++) px(x, 110, BLUE);
    for (int p = 0; p < 2; p++) { // les deux pseudos, puis « . . . » ou PRET
      bool self = p == 0, ok = self ? net.ready : net.friendReady; int c = self ? mine : other, y = 132 + p * 32; pacman(12, y - 4, rgb(c), !ok); text(cut(self ? name : pal, 14), 5, y, rgb(c));
      if (ok) text(tr(L"PRÊT!"), 21, y, WHITE); else { int n = (int)(t * 2.5) % 4; for (int i = 0; i < n; i++) glyph(L'.', (21 + 2 * i) * 8, y, GREY); }
    }
    if (net.ready) { if (blink()) centre(tr(L"EN ATTENTE DE ") + cut(pal, 13), 216, CYAN); }
    else { if (net.friendReady) centre(cut(pal, 13) + tr(L" T'ATTEND!"), 200, CYAN); centre(tr(L"← → POUR CHANGER"), 220, PINK); button(tr(L"ENTRÉE QUAND TU ES PRÊT"), 238, YELLOW, 13, blink()); }
    button(tr(L"ÉCHAP: RETOUR"), 275, GREY, 0x1B);
  }
  // ---- a deux : mode de jeu et reglages. En ligne, l'hote choisit et l'invite regarde. Ligne 0 : le mode ; les suivantes : ses reglages.
  int line = 0;
  static int lines(const Rules& r) { return r.mode == Rules::NORMAL ? 5 : r.mode == Rules::TURNS ? 3 : 4; }
  // Change la valeur d'une ligne ; faux si elle est deja au bout.
  static bool shift(int row, int d, Rules& r, bool& easy, int& speed, int modes = Rules::MODES) {
    const Rules was = r; const bool e = easy; const int s = speed, m = r.mode; if (!d) return false;
    if (row == 0) { if (m + d < 0 || m + d >= modes) return false; r.mode = (uint8_t)(m + d); return true; }
    if (m == Rules::TURNS) { if (row == 1) easy = d < 0; else speed = std::min(2, std::max(0, speed + d)); return e != easy || s != speed; }
    if (m == Rules::NORMAL) { if (row == 1) easy = d < 0; else if (row == 2) speed = std::min(2, std::max(0, speed + d)); else if (row == 3) r.lives = Rules::in(r.lives + d, 1, Rules::LIVES); else r.level = Rules::in(r.level + d, 1, Rules::LEVELS); }
    else if (row == 1) { if (r.rounds[m] + 2 * d >= Rules::least(m) && r.rounds[m] + 2 * d <= Rules::most(m)) r.rounds[m] = (uint8_t)(r.rounds[m] + 2 * d); }
    else if (row == 2) r.ghosts[m] = Rules::in(r.ghosts[m] + d, Rules::few(m), Rules::many(m)); else speed = std::min(2, std::max(0, speed + d));
    return e != easy || s != speed || was.lives != r.lives || was.level != r.level || was.rounds[m] != r.rounds[m] || was.ghosts[m] != r.ghosts[m];
  }
  void modes(const Online& net) {
    const bool here = net.state == Online::OFF, host = here || !net.me; const Rules& r = here ? duo : net.rules; const bool e = here ? easy != 0 : net.easy; const int m = r.mode, v = here ? speed : net.speed, all = Rules::MODES + here; std::wstring pal = wide(net.friendUser); if (pal.empty()) pal = tr(L"TON AMI");
    if (host) centre(tr(L"CHOISIS LE MODE"), 24, YELLOW); else centre(cut(pal, 13) + tr(L" CHOISIT..."), 24, YELLOW);
    static const wchar_t* const name_[Rules::MODES + 1] = {L"PARTIE NORMALE", L"VERSUS", L"PASTILLE ROYALE", L"TOUR À TOUR"};
    static const wchar_t* const about[Rules::MODES + 1][2] = {{L"ENSEMBLE, VIES EN COMMUN,", L"CHACUN SON SCORE."}, {L"L'UN EST PAC-MAN, L'AUTRE", L"UN FANTÔME. ON ÉCHANGE."}, {L"LA SUPER-PASTILLE TE REND", L"GÉANT: MANGE TON AMI!"}, {L"COMME SUR LA BORNE", L"CHACUN SON SCORE."}};
    // Le mode choisi au milieu, avec une fleche de chaque cote tant qu'il y en a d'autres.
    if (host && line == 0) pacman(8, 54); centre(tr(name_[m]), 58, line == 0 || !host ? WHITE : ORANGE);
    if (host) { arrow(0, -1, 32, 58, m > 0, true); arrow(0, 1, 208, 58, m + 1 < all, true); }
    for (int i = 0; i < all; i++) for (int y = 0; y < 3; y++) for (int u = 0; u < 3; u++) px(115 - 5 * all + 10 * i + u, 74 + y, i == m ? YELLOW : GREY);
    centre(tr(about[m][0]), 90, CYAN); centre(tr(about[m][1]), 103, CYAN); for (int x = 16; x < 208; x++) px(x, 122, BLUE);
    auto at = [](int i) { return 140 + 22 * (i - 1); }; auto row = [&](int i, const wchar_t* label, int n, int least, int most) { option(i, at(i), label, std::to_wstring(n), n > least, n < most, host); };
    if (m == Rules::NORMAL || m == Rules::TURNS) { hardness(1, at(1), e, host); pace(2, at(2), v, host); }
    if (m == Rules::NORMAL) { row(3, L"VIES", r.lives, 1, Rules::LIVES); row(4, L"NIVEAU", r.level, 1, Rules::LEVELS); }
    else if (m != Rules::TURNS) { row(1, L"MANCHES", r.rounds[m], Rules::least(m), Rules::most(m)); row(2, m == Rules::VERSUS ? L"FANTÔMES EN +" : L"FANTÔMES", r.ghosts[m], Rules::few(m), Rules::many(m)); pace(3, at(3), v, host); }
    if (here) button(tr(m == Rules::TURNS ? L"ENTRÉE POUR JOUER" : L"ENTRÉE POUR CHOISIR"), 246, YELLOW, 13, blink());
    else if (!host || net.go) { if (blink()) centre(tr(L"EN ATTENTE DE ") + cut(pal, 13), 246, CYAN); } else button(tr(L"ENTRÉE POUR JOUER"), 246, YELLOW, 13, blink());
    button(tr(L"ÉCHAP: RETOUR"), 275, GREY, 0x1B);
  }
  void end(const Online& net) {
    bool online = net.state != Online::OFF; int c[2] = {online ? net.col[0] : first, online ? net.col[1] : color}; std::wstring who[2] = {colorName(c[0]), colorName(c[1])};
    if (online) { std::wstring pal = wide(net.friendUser); who[net.me] = cut(name, 14); if (!pal.empty()) who[!net.me] = cut(pal, 14); }
    const Rules& ru = online ? net.rules : duo; if (ru.mode == Rules::DUEL) centre(tr(L"MANCHES GAGNÉES"), 70, CYAN);
    centre(tr(L"PARTIE TERMINÉE"), 48, YELLOW); for (int p = 0; p < 2; p++) centre(who[p] + L": " + std::to_wstring(ends[p]), 90 + 16 * p, rgb(c[p]));
    int w = ends[1] > ends[0]; centre(ends[0] == ends[1] ? std::wstring(tr(L"ÉGALITÉ!")) : who[w] + tr(L" GAGNE!"), 136, WHITE); if (ru.mode == Rules::NORMAL) { centre(tr(L"TOTAL: ") + std::to_wstring(ends[0] + ends[1]), 156, CYAN); centre(totalTime(), 176, WHITE); }
    if (net.state == Online::DONE && net.ready) centre(tr(L"EN ATTENTE DE TON AMI"), 220, CYAN);
    else { if (net.state == Online::DONE && net.friendReady) centre(tr(L"TON AMI VEUT REJOUER!"), 200, CYAN); button(tr(L"ENTRÉE POUR REJOUER"), 220, YELLOW, 13, blink()); }
    if (online && !net.ready) { centre(tr(L"← → TA COULEUR"), 244, rgb(c[net.me])); zone(48, 240, 24, 15, KEY, 0x25); zone(72, 240, 104, 15, KEY, 0x27); }
    button(tr(L"ÉCHAP: MENU"), 275, GREY, 0x1B);
  }
  // Fin d'une partie seul : le score et le temps total. Un nouveau record defile, puis brille en blanc.
  double shown = 0, total = 0; bool fresh = false;   // total : temps de la partie, en secondes ; fresh : nouveau record
  std::wstring totalTime() const { return tr(L"TEMPS TOTAL: ") + Progress::text((uint64_t)(total * 1000), false); }
  double shine() const { double d = t - shown - 1 - .22 * std::to_string(reached).size(); return d < 0 ? 0 : std::exp(-d * 1.6) + .35 + .2 * std::sin(d * 3); } // brillance du score
  void record() {
    double a = fresh ? t - shown : 1e3; centre(tr(L"PARTIE TERMINÉE"), 48, YELLOW); centre(fresh ? tr(L"NOUVEAU HIGH SCORE!") : L"SCORE", 92, CYAN); centre(easy ? tr(L"MODE FACILE") : tr(L"MODE NORMAL"), 108, GREY);
    std::wstring s = std::to_wstring(reached); std::wstring r = s; for (size_t i = 0; i < s.size(); i++) if (a < 1 + .22 * i) r[i] = (wchar_t)(L'0' + ((uint32_t)(a * 24) * 7 + i * 5 + (uint32_t)(a * 11)) % 10);
    double done = a - 1 - .22 * s.size(), flash = fresh ? shine() : 0; int W = 16 * (int)s.size(), X = (224 - W) / 2, Y = 134; static uint8_t on[24][224]; memset(on, 0, sizeof on);
    for (size_t k = 0; k < r.size(); k++) for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) if (tilePx(0x30 + r[k] - L'0', i / 2, j / 2)) { int x = X + 16 * (int)k + i; if (x >= 0 && x < 224) on[j + 4][x] = 1; }
    for (int j = 0; j < 24; j++) for (int x = 0; x < 224; x++) { if (on[j][x]) { px(x, Y + j, done < 0 ? GREY : 0xFFFFFF); continue; } int n = 0; for (int v = -3; v <= 3; v++) for (int u = -3; u <= 3; u++) if (j + v >= 0 && j + v < 24 && x + u >= 0 && x + u < 224) n += on[j + v][x + u]; int g = (int)std::min(200., n * flash * 9); if (g > 6) { clear = (uint32_t)(255 - g) << 24; px(x, Y + j, 0xFFFFFF); clear = 0; } }
    centre(totalTime(), 180, WHITE);
    button(tr(L"ENTRÉE POUR REJOUER"), 220, YELLOW, 13, blink()); button(tr(L"ÉCHAP: MENU"), 275, GREY, 0x1B);
  }
  // Cadre sombre au bord double, comme les murs du labyrinthe. fade : transparence en plus, de 0 a 255.
  void frame(int X, int Y, int W, int H, uint32_t fade) {
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
      double dx = std::max(0., std::fabs(i + .5 - W / 2.) - (W / 2. - 8)), dy = std::max(0., std::fabs(j + .5 - H / 2.) - (H / 2. - 8)), d = 8 - std::sqrt(dx * dx + dy * dy); if (d < 0) continue;
      bool line = d < 1.05 || (d >= 3.5 && d < 4.55); clear = std::max(fade, line ? 0u : 40u) << 24; px(X + i, Y + j, line ? 0x2121DE : 0x010101);
    }
    clear = 0;
  }
  // Question au milieu de l'ecran, dans un cadre comme les murs du labyrinthe. k : apparition, kind : ASK_ (oui, non), OFFER (et ne pas rappeler), WAIT_ (sans reponse), NOTE_ (a fermer), DONE_ (niveau 255 fini, faire le 256 ?), pick : choix en cours.
  enum { ASK_, OFFER, WAIT_, NOTE_, DONE_ };
  static bool yesNo(int kind) { return kind == ASK_ || kind == OFFER || kind == DONE_; }
  void question(uint32_t* out, const namco_t* sys, const std::wstring& q, const std::wstring& more, int kind, int pick, double k) {
    img = out; m = sys; std::fill(img, img + 224 * 288, 0u); if (k <= 0) return; whole(); uint32_t fade = (uint32_t)std::lround((1 - std::min(1., k)) * 255); lift = (int)std::lround((1 - k) * 8);
    const int X = 12, Y = 98, W = 200, H = kind == OFFER ? 104 : 86;
    frame(X, Y, W, H, fade);
    clear = fade << 24; const bool last = kind == DONE_; centre(q, more.empty() ? Y + 22 : last ? Y + 10 : Y + 16, YELLOW); if (!more.empty()) centre(more, last ? Y + 35 : Y + 33, PINK);
    if (kind == NOTE_) centre(tr(L"ENTRÉE: FERMER"), Y + 58, blink() ? WHITE : GREY);
    if (last) { centre(totalTime(), Y + 22, WHITE); centre(tr(L"POUR FINIR ?"), Y + 46, PINK); }
    if (yesNo(kind)) { text(tr(L"OUI"), 8, Y + 58, pick == 0 ? WHITE : GREY); text(tr(L"NON"), 19, Y + 58, pick == 1 ? WHITE : GREY); if (kind == OFFER) text(tr(L"NE PAS RAPPELER"), 8, Y + 80, pick == 2 ? WHITE : GREY); pacman(pick == 1 ? 130 : 42, Y + (pick == 2 ? 76 : 54)); }
    whole();
  }
  // Petit texte par-dessus le jeu.
  // Vies en reserve : a partir de 4, une seule icone suivie de X4, X5... L'icone est celle que la borne vient de dessiner en bas a gauche.
  static constexpr int LIVES = 4; uint32_t icon[256] = {}; bool known = false;
  bool lives(uint32_t* out, const namco_t* sys, int n) {
    enum { X = 16, Y = 272, WIDE = 80 };          // cinq icones de 16 points
    if (n > 0 && (n < LIVES || !known)) { bool lit = false; for (int i = 0; i < 256; i++) lit |= (out[(Y + i / 16) * 224 + X + i % 16] & 0xFFFFFF) != 0; if (lit) { for (int i = 0; i < 256; i++) icon[i] = out[(Y + i / 16) * 224 + X + i % 16]; known = true; } }
    if (n < LIVES || !known) return false; for (int j = 0; j < 16; j++) { std::fill(out + (Y + j) * 224 + X, out + (Y + j) * 224 + X + WIDE, 0u); std::copy(icon + j * 16, icon + j * 16 + 16, out + (Y + j) * 224 + X); }
    img = out; m = sys; whole(); int x = X + 20; for (wchar_t w : L"X" + std::to_wstring(n)) { glyph(w, x, Y + 4, WHITE); x += 8; } return true;
  }
  // Reprise apres une pause : un grand chiffre au milieu, avec un bord vide pour rester lisible. age : de 0 a 1 pendant ce chiffre.
  void count(uint32_t* out, const namco_t* sys, int digit, float age, uint32_t c) {
    img = out; m = sys; const int k = age < .10f ? 10 : age < .18f ? 9 : 8, x0 = 112 - 4 * k, y0 = 148 - 4 * k, edge = 3; uint32_t fade = age > .75f ? (uint32_t)(255 * std::min(1.f, (age - .75f) * 4)) << 24 : 0;
    auto on = [&](int x, int y) { return x >= 0 && y >= 0 && x < 8 * k && y < 8 * k && tilePx('0' + digit, x / k, y / k) != 0; };
    for (int y = -edge; y < 8 * k + edge; y++) for (int x = -edge; x < 8 * k + edge; x++) { uint32_t& o = out[(y0 + y) * 224 + x0 + x]; if (on(x, y)) { o = c | fade; continue; } bool near_ = false; for (int v = -edge; v <= edge && !near_; v++) for (int u = -edge; u <= edge; u++) if (on(x + u, y + v)) { near_ = true; break; } if (near_) o = 0; }
  }
  // ---- F10 en ligne
  void body(int code, uint32_t c, int x, int y) { for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) if (int p = spritePx(code, i, j)) if (uint32_t k = colour(1, p)) { if ((k & 0xFFFF) == 0) k = c; else if ((k & 0xC0C0C0) == 0xC0C0C0) k = EYE; px(x + i, y + j, k); } }
  void pordIntro(uint32_t* out, const namco_t* sys, const Pord& p, const std::wstring& who, bool mine, bool day, uint32_t (*dark)(uint32_t)) {
    img = out; m = sys; whole(); std::fill(out + 16 * 224, out + 272 * 224, 0u); const int t = p.t, step = t / 8 & 1, Y = 132;
    auto ink = [&](uint32_t c) { return day ? dark(c) : c; }; auto ease = [](double k) { k = std::min(1., std::max(0., k)); return k * k * (3 - 2 * k); };
    auto say = [&](const std::wstring& s, int cx, int y, uint32_t c) { const int w = 8 * (int)s.size(); int x = std::max(4, std::min(220 - w, cx - w / 2)); for (wchar_t q : s) { glyph(q, x, y, ink(c)); x += 8; } };
    static const wchar_t* const names[4] = {L"BLINKY", L"PINKY", L"INKY", L"CLYDE"}; static const uint32_t team[4] = {0xFF0000, 0xFFB8FF, 0x00FFFF, 0xFFB852};
    const bool turned = t >= Pord::COME; const double slide = ease((t - Pord::SLIDE) / 40.); int seat = 0;
    for (int i = 0; i < 4; i++) {
      const bool stays = p.keep >> i & 1; const int rank = seat; seat += stays; if (t < Pord::SHOW + i * Pord::EACH) continue;
      if (!stays && (t >= Pord::GONE_ || (t >= Pord::LEAVE && t / 5 % 2))) continue;
      const double from = 28 + 56 * i, cx = stays ? from + (44 + 56 * rank - from) * slide : from;
      body((turned ? 0x20 : 0x22) + step, team[i], (int)std::lround(cx) - 8, Y); say(names[i], (int)std::lround(cx), Y + 24, team[i]);
    }
    if (t < Pord::COME) return;
    const double k = std::min(1., (t - Pord::COME) / (double)(Pord::HERE - Pord::COME)); const int cx = 172, x = (int)std::lround(240 + (cx - 240) * k), hop = t >= Pord::SAY && t < Pord::SAY + 24 ? (int)std::lround(5 * std::sin((t - Pord::SAY) * 3.14159 / 12) * ((t - Pord::SAY) < 12 ? 1 : -.6)) : 0;
    body(0x24 + step, Pord::RGB, x - 8, Y - hop);
    if (t >= Pord::HERE) say(L"PORD", cx, Y + 24, Pord::RGB);
    if (t >= Pord::SAY && t < Pord::POINT) { std::wstring s = L"HEY, I'M PORD"; s.resize(std::min(s.size(), (size_t)((t - Pord::SAY) / 4))); const int x0 = 220 - 13 * 8; for (size_t i = 0; i < s.size(); i++) glyph(s[i], x0 + 8 * (int)i, Y - 22, ink(WHITE)); }
    if (t < Pord::POINT) return;
    const int bob = (int)std::lround(2.5 * std::sin((t - Pord::POINT) * .16)); static const int wide[12] = {2, 2, 2, 2, 2, 2, 7, 6, 5, 4, 3, 2};
    for (int j = 0; j < 12; j++) for (int i = -wide[j]; i < wide[j]; i++) px(cx + i, Y - 17 + j + bob, ink(YELLOW));
    say(who.substr(0, 26), cx, Y - 32, YELLOW);
    if (t >= Pord::POINT + 45) centre(tr(mine ? L"ATTRAPE PAC-MAN !" : L"ÉCHAPPE À PORD !"), Y + 64, ink(WHITE));
  }
  // me : le joueur de ce PC en ligne, -1 si les deux jouent ici.
  // Versus et Pastille Royale, par-dessus le jeu : annonce de la manche, resultat, manches gagnees et chronometre. c : couleurs des joueurs.
  void match(uint32_t* out, const namco_t* sys, const Match& k, int me, const std::wstring (&who)[2], const uint32_t (&c)[2], uint32_t (*ink)(uint32_t)) {
    auto put = [&](const std::wstring& s, int y, uint32_t col) { overlay(out, sys, s, y, ink(col)); };
    const std::wstring count = tr(L"MANCHE ") + std::to_wstring(k.round + 1) + L"/" + std::to_wstring(k.rounds);
    if (k.stage == Match::ROUND && !k.live) { put(count, 112, YELLOW); if (k.duel()) put(tr(L"MANGE LA SUPER-PASTILLE !"), 184, WHITE); else if (me < 0) put(tr(L"FANTÔME: ") + who[k.hunter()], 184, c[k.hunter()]); else put(tr(k.hunter() == me ? L"ATTRAPE PAC-MAN !" : L"ÉCHAPPE AUX FANTÔMES !"), 184, c[me]); }
    if (k.frozen()) {
      if (k.versus()) put(tr(k.winner == k.hunter() ? L"LE FANTÔME A GAGNÉ !" : L"PAC-MAN A GAGNÉ !"), 112, c[k.winner & 1]);
      else if (k.winner == Match::NOBODY) put(tr(L"TEMPS ÉCOULÉ!"), 112, WHITE); else put(cut(who[k.winner], 14) + tr(L" GAGNE!"), 112, c[k.winner]);
      put(count, 184, YELLOW);
    }
    if (!k.duel()) return;
    // En bas a gauche : manches gagnees par chacun, puis le temps qui reste.
    img = out; m = sys; whole(); for (int y = 272; y < 288; y++) std::fill(out + y * 224 + 8, out + y * 224 + 120, 0u);
    const std::wstring a = std::to_wstring(k.wins[0]), b = std::to_wstring(k.wins[1]); const int left = k.seconds(); wchar_t q[8]; swprintf(q, 8, L"%d:%02d", left / 60, left % 60);
    text(a, 2, 276, ink(c[0])); text(L"-", 4, 276, ink(GREY)); text(b, 6, 276, ink(c[1])); text(q, 9, 276, ink(left <= 10 ? (k.clock / 15 & 1 ? ORANGE : WHITE) : WHITE));
  }
  void overlay(uint32_t* out, const namco_t* sys, const std::wstring& s, int y, uint32_t c) {
    img = out; m = sys; whole(); int w = 8 * (int)s.size() + 8, x = (224 - w) / 2; for (int j = -4; j < 11; j++) for (int i = 0; i < w; i++) px(x + i, y + j, 0); centre(s, y, c);
  }
};

// Sons de navigation tires des bruits du jeu. On fait jouer a la borne, en accelere et sans rien afficher, ses propres routines
// de son, on note les reglages de sa puce image par image, puis on rejoue ces notes plus courtes et plus douces.
#pragma once
#include <algorithm>
#include <cmath>
#include "game.h"
#include "sons.h"

struct Bruits {
  struct Tick { uint32_t freq[3]; uint8_t vol[3], wave[3]; };
  typedef std::vector<Tick> Notes;
  enum { LIFE = 0x4E9C, EFFECT = 0x4EBC };        // cases ou le jeu demande un bruit : un bit par bruit

  Game& g; Notes heard; int quiet = 0;
  explicit Bruits(Game& game) : g(game) {}

  // Une boucle de quelques octets, ecrite dans une zone libre de la copie de la ROM, remplace le jeu le temps de l'ecoute.
  Notes listen(int cell, int bits, int longest = 130) {
    static const uint8_t loop[] = {0xF3, 0x31,0xC0,0x4F, 0x32,0xE5,0x50, 0xCD,0x0C,0x2D, 0xCD,0xC1,0x2C, 0x18,0xF5};
    namco_t* m = g.m; heard.clear(); quiet = 0; g.load(*g.pristine); g.silent = m->no_video = true;
    auto trap = m->trap; void* user = m->trap_user; m->trap = [](void* u, int n) { if (n == 5) ((Bruits*)u)->tick(); }; m->trap_user = this;
    memcpy(m->rom_cpu + 0x0F40, loop, sizeof loop); memset(&g.ram(0x4E8C), 0, 0x74); g.ram(cell) = (uint8_t)bits;
    m->int_enable = 0; m->pins = z80_prefetch(&m->cpu, 0x0F40);
    for (int i = 0; i < 2000 && quiet < 6 && (int)heard.size() < longest; i++) namco_exec(m, 200);
    m->trap = trap; m->trap_user = user; memcpy(m->rom_cpu, g.rom, sizeof g.rom); g.load(*g.pristine); g.silent = m->no_video = false;
    auto dead = [](const Tick& t) { return !t.vol[0] && !t.vol[1] && !t.vol[2]; };
    while (!heard.empty() && dead(heard.back())) heard.pop_back();
    while (!heard.empty() && dead(heard.front())) heard.erase(heard.begin());
    return heard;
  }
  void tick() {
    const uint8_t* r = &g.ram(0x4E8C); auto nib = [&](int at, int n, int first) { uint32_t v = 0; for (int i = 0; i < n; i++) v |= (uint32_t)(r[at + i] & 15) << 4 * (first + i); return v; };
    Tick t = {{nib(0, 5, 0), nib(6, 4, 1), nib(11, 4, 1)}, {(uint8_t)(r[5] & 15), (uint8_t)(r[10] & 15), (uint8_t)(r[15] & 15)}, {(uint8_t)(g.ram(0x4E9F) & 7), (uint8_t)(g.ram(0x4EAF) & 7), (uint8_t)(g.ram(0x4EBF) & 7)}};
    for (int i = 0; i < 3; i++) if (!t.freq[i]) t.vol[i] = 0;
    heard.push_back(t); quiet = t.vol[0] | t.vol[1] | t.vol[2] ? 0 : quiet + 1;
  }

  // pace : duree d'une image (1 = celle du jeu) ; pitch : hauteur ; soft : 0 brut a 1 tres feutre ; loud : crete de 0 a 1.
  static std::vector<int16_t> render(const uint8_t* rom, const Notes& n, double pace, double pitch, double soft, double loud, bool echo = false) {
    std::vector<float> o; double ph[3] = {}, vol[3] = {}; int len = (int)(44100 / 60.6 * pace);
    for (auto& t : n) for (int i = 0; i < len; i++) {
      double v = 0; for (int k = 0; k < 3; k++) {
        vol[k] += (t.vol[k] - vol[k]) * .012; if (vol[k] < .01) continue; ph[k] = std::fmod(ph[k] + t.freq[k] * 96000. / 1048576 * 32 / 44100 * pitch, 32.); // 96 kHz, compteur de 20 bits
        int a = (int)ph[k] & 31; v += ((rom[t.wave[k] * 32 + a] & 15) - 7.5) * vol[k];
      }
      o.push_back((float)v);
    }
    size_t body = o.size(); if (!body) return {}; size_t fade = std::min(body / 2, (size_t)1300); for (size_t i = 0; i < fade; i++) o[body - 1 - i] *= (float)i / fade;
    // Deux filtres doux et une petite resonance, un peu differente a gauche et a droite.
    float a = 0, b = 0, c = (float)(.62 - .5 * soft), dc = 0; for (auto& v : o) { dc += (v - dc) * .002f; a += (v - dc - a) * c; b += (a - b) * c; v = b; }
    o.resize(body + 7000); std::vector<float> s(o.size() * 2); static const int tap[2][3] = {{1190, 2477, 4231}, {1433, 2851, 4639}}; static const float gain[3] = {.22f, .13f, .06f}; float top = 1e-6f;
    for (size_t i = 0; i < o.size(); i++) for (int e = 0; e < 2; e++) { float v = i < body ? o[i] : 0; for (int k = 0; k < 3; k++) if (i >= (size_t)tap[e][k]) v += o[i - tap[e][k]] * gain[k]; s[i * 2 + e] = v; top = std::max(top, std::fabs(v)); }
    if (echo) { // deux repetitions feutrees, une de chaque cote
      size_t n = o.size(); static const int late[2] = {5730, 11460}; static const float g[2][2] = {{.34f, .20f}, {.09f, .15f}}; s.resize((n + late[1]) * 2); std::vector<float> dry(s.begin(), s.begin() + n * 2);
      for (int k = 0; k < 2; k++) { float lp = 0; for (size_t i = 0; i < n; i++) { lp += ((dry[i * 2] + dry[i * 2 + 1]) / 2 - lp) * .16f; for (int e = 0; e < 2; e++) s[(i + late[k]) * 2 + e] += lp * g[k][e]; } }
      top = 1e-6f; for (float v : s) top = std::max(top, std::fabs(v));
    }
    std::vector<int16_t> r(s.size()); for (size_t i = 0; i < s.size(); i++) r[i] = (int16_t)(s[i] / top * loud * 32767); return r;
  }
  // Une note simple qui s'eteint, dans l'unite de la puce.
  static Notes note(double hz, int frames, int wave) { Notes n; for (int i = 0; i < frames; i++) { Tick t{}; t.freq[0] = (uint32_t)(hz * 1048576 / 96000); t.vol[0] = (uint8_t)std::lround(13. * (frames - i) / frames); t.wave[0] = (uint8_t)wave; n.push_back(t); } return n; }
  // Petite salle : quatre boucles amorties et deux diffuseurs, un peu differents a gauche et a droite. wet : part de la salle.
  static std::vector<int16_t> hall(const std::vector<int16_t>& in, float wet, float tail) {
    size_t n = in.size() / 2, all = n + (size_t)(44100 * tail); std::vector<float> o(all * 2); float top = 1e-6f, crest = 0; for (int16_t v : in) crest = std::max(crest, std::fabs((float)v));
    for (int e = 0; e < 2; e++) { std::vector<float> sum(all); for (int len : {1116, 1277, 1422, 1617}) { len += e * 23; std::vector<float> b(len); float lp = 0, g = std::pow(10.f, -3.f * len / 44100 / tail); for (size_t i = 0; i < all; i++) { float& c = b[i % len]; lp += (c - lp) * .45f; sum[i] += c; c = (i < n ? in[i * 2 + e] : 0) + lp * g; } }
      for (int len : {556, 225}) { len += e * 23; std::vector<float> b(len); for (auto& v : sum) { size_t i = &v - sum.data(); float& c = b[i % len]; float x = v + c * .5f, y = c - x * .5f; c = x; v = y; } }
      for (size_t i = 0; i < all; i++) { float end = std::min(1.f, (all - i) / 4000.f), v = ((i < n ? in[i * 2 + e] : 0) + sum[i] * .25f * wet) * end; o[i * 2 + e] = v; top = std::max(top, std::fabs(v)); } }
    std::vector<int16_t> r(o.size()); for (size_t i = 0; i < o.size(); i++) r[i] = (int16_t)(o[i] / top * crest); return r;
  }
  static Notes back(Notes n) { std::reverse(n.begin(), n.end()); return n; }
  static Notes cut(Notes n, size_t first, size_t count) { if (first >= n.size()) return {}; n.erase(n.begin(), n.begin() + first); if (n.size() > count) n.resize(count); return n; }
  static Notes join(Notes a, const Notes& b) { a.insert(a.end(), b.begin(), b.end()); return a; }

  // Remplace les sons fabriques ; si la ROM ne repond pas comme prevu, ils restent.
  void fill(Sounds& s, const uint8_t* rom) {
    s.pcm[Sounds::TICK] = hall(render(rom, note(440, 9, 0), 1, 1, .55, .34), .9f, .55f); s.pcm[Sounds::GO] = hall(render(rom, join(note(660, 4, 0), note(880, 14, 0)), 1, 1, .5, .36), .9f, .9f); // compte a rebours, puis reprise
    Notes wa = listen(EFFECT, 1), ka = listen(EFFECT, 2), fruit = listen(EFFECT, 4), ghost = listen(EFFECT, 8), end = listen(EFFECT, 0x20), life = listen(LIFE, 1), coin = listen(LIFE, 2);
    auto put = [&](std::vector<int16_t>& to, const Notes& n, double pace, double pitch, double soft, double loud, bool echo = false) { if (n.size() > 2 && n.size() < 125) to = render(rom, n, pace, pitch, soft, loud, echo); };
    put(s.pcm[Sounds::MOVE], wa, .8, 1, .75, .20); put(s.other, ka, .8, 1, .75, .20);
    put(s.pcm[Sounds::CHANGE], join(wa, ka), .7, 1.25, .6, .26);
    put(s.pcm[Sounds::OK], fruit, .75, .6, .55, .36, true);           // le fruit, plus grave, avec un petit echo
    put(s.pcm[Sounds::BACK], back(ghost), .4, 3, .7, .28);          // le fantome mange, a l'envers
    put(s.pcm[Sounds::ERR], back(end), 1.1, .35, .6, .32);
    put(s.pcm[Sounds::PLAYER], coin, .7, 1, .65, .30);
    put(s.pcm[Sounds::LINKED], cut(life, 0, 60), .8, 1, .65, .32);
  }
};

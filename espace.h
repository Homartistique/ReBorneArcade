// Son 3D : chaque voix de la puce est placee la ou se trouve ce qui fait du bruit a l'ecran.
// Gauche / droite : volume, leger retard et son adouci a l'oreille opposee, jamais un cote seul. Haut : devant, clair. Bas : derriere, feutre.
// Mode acoustique : en plus, les rebonds calcules sur le terrain (terrain.h) et une reverberation reglee par lui.
#pragma once
#include <algorithm>
#include <cmath>
#include "terrain.h"

struct Espace {
  static constexpr int RING = 1024, LONG = 1 << 15, LINES = 8;     // puissances de deux
  int mode = 0;                                         // 0 normal, 1 3D, 2 3D acoustique
  struct Voice { float side = 0, front = 0, wall = 0, s = 0, f = 0, w = 0, tone = 0, body = 0, dull = 0, shade[2] = {}, ring[RING] = {}; } v[3];
  unsigned n = 0;
  int series = 0;                                       // fantomes manges de suite, tant que leur bruit joue : plus fort, avec un echo et une salle a lui

  void place(int voice, float side, float front, float wall = 0) { v[voice].side = clamp(side); v[voice].front = clamp(front); v[voice].wall = wall; } // de -1 a 1 ; wall : murs entre la source et l'oreille, 0 a 1
  void hush() { for (auto& o : v) { o.tone = o.body = o.dull = o.shade[0] = o.shade[1] = 0; std::fill(o.ring, o.ring + RING, 0.f); } std::fill(&past[0][0], &past[0][0] + 2 * LONG, 0.f); for (auto& l : line) { std::fill(l.b, l.b + 4096, 0.f); l.lp = 0; } soft[0] = soft[1] = 0; std::fill(&trail[0][0], &trail[0][0] + 2 * LONG, 0.f); for (auto& l : hall) { std::fill(l.b, l.b + 4096, 0.f); l.lp = 0; } damp[0] = damp[1] = lift = 0; }

  // Nouveaux rebonds : on glisse des anciens vers les nouveaux en 50 ms, sans clic. which : 0 bruits de Pac-Man, 1 sirene.
  void room(int which, const Acoustics& a) { Early& e = early[which]; if (e.mix < 1) { e.next = a; e.wait = true; } else { e.now ^= 1; e.set[e.now] = a; e.mix = 0; } if (!which) { goalTail = a.tail; goalTone = a.tone; for (int i = 0; i < LINES; i++) goal[i] = std::pow(10.f, -3.f * LEN(i) / 44100.f / a.last); } }

  // Un echantillon : in = les trois voix, out = gauche, droite.
  void mix(const float in[3], float out[2]) {
    if (!mode) { out[0] = out[1] = in[0] + in[1] + in[2]; return; }
    out[0] = out[1] = 0; float dry[3]; lift += ((series ? 1 + (std::min(series, 4) - 1) * .15f : 0) - lift) * .004f; const float send = in[2] * lift; // glisse en 6 ms
    for (int k = 0; k < 3; k++) {
      Voice& o = v[k]; o.s += (o.side - o.s) * .0012f; o.f += (o.front - o.f) * .0012f; o.w += ((mode == 2 ? o.wall : 0) - o.w) * .0004f; // glisse en 20 ms environ
      o.dull += (in[k] - o.dull) * .10f; const float raw = k == 2 ? in[k] * (1 + .4f * std::min(1.f, lift)) : in[k]; float s = raw + (o.dull * .95f - raw) * o.w; dry[k] = s;      // derriere un mur, il ne reste que les graves
      float back = std::max(0.f, -o.f), ahead = std::max(0.f, o.f); o.body += (s - o.body) * .22f; o.tone += (o.body - o.tone) * .5f;
      float x = s + (o.tone * 1.12f - s) * back * .85f + (s - o.body) * ahead * .45f; o.ring[n & (RING - 1)] = x;
      float a = (1 + o.s * .60f) * .7853982f, g[2] = {std::cos(a) * 1.38f, std::sin(a) * 1.38f};
      for (int e = 0; e < 2; e++) {
        float away = std::max(0.f, e ? -o.s : o.s), d = away * 24, i = std::floor(d), q = d - i; auto at = [&](int b) { return o.ring[(n - b) & (RING - 1)]; }; // 24 echantillons : un demi-millieme de seconde
        float y = at((int)i) * (1 - q) + at((int)i + 1) * q; o.shade[e] += (y - o.shade[e]) * (1 - .72f * away);
        out[e] += o.shade[e] * g[e] + (mode == 1 ? at(e ? 611 : 397) * .22f * back : 0); // derriere : un peu de piece autour
      }
    }
    if (mode == 2) reverb(dry, out);
    feast(send, out);
    n++;
  }
  static float clamp(float x) { return x < -1 ? -1.f : x > 1 ? 1.f : x; }

private:
  struct Early { Acoustics set[2], next; int now = 0; float mix = 1; bool wait = false; } early[2];
  struct Line { float b[4096] = {}; float lp = 0; } line[LINES]; float past[2][LONG] = {}, soft[2] = {}, goal[LINES] = {}, keep[LINES] = {}, goalTail = 0, tail = 0, goalTone = .5f, tone = .5f;
  // Bruit du fantome mange : echo qui passe d'une oreille a l'autre, puis une petite salle. L'un et l'autre s'eteignent d'eux-memes apres le bruit.
  float trail[2][LONG] = {}, damp[2] = {}, lift = 0; Line hall[4];
  void feast(float x, float out[2]) {
    const unsigned at = n & (LONG - 1); const float old[2] = {trail[0][(n - 7056) & (LONG - 1)], trail[1][(n - 7056) & (LONG - 1)]}; // 160 ms
    for (int c = 0; c < 2; c++) damp[c] += (old[c] - damp[c]) * .35f;
    trail[0][at] = x * .55f + damp[1] * .45f; trail[1][at] = damp[0] * .62f; float o[4], sum = 0;
    static const int len[4] = {1427, 1801, 2293, 2939}; static const float keep_[4] = {.80f, .76f, .70f, .63f}; // environ 1 s
    for (int i = 0; i < 4; i++) { Line& l = hall[i]; l.lp += (l.b[(n - len[i]) & 4095] - l.lp) * .5f; o[i] = l.lp; sum += o[i]; }
    for (int i = 0; i < 4; i++) hall[i].b[at & 4095] = (o[i] - sum * .5f) * keep_[i] + (x + damp[i & 1] * .5f) * .5f;
    out[0] += damp[0] * .75f + (o[0] - o[2]) * .30f; out[1] += damp[1] * .75f + (o[1] - o[3]) * .30f;
  }
  static int LEN(int i) { static const int l[LINES] = {1031, 1327, 1523, 1871, 2053, 2411, 2687, 3109}; return l[i]; }

  void reverb(const float dry[3], float out[2]) {
    past[0][n & (LONG - 1)] = dry[2] + dry[0] * .45f; past[1][n & (LONG - 1)] = dry[1] * .45f; float wet[2] = {};
    for (int q = 0; q < 2; q++) {
      Early& e = early[q]; if (e.mix < 1) { e.mix = std::min(1.f, e.mix + 1 / 2200.f); } else if (e.wait) { e.wait = false; e.now ^= 1; e.set[e.now] = e.next; e.mix = 0; }
      auto sum = [&](const Acoustics& a, float k) { if (k <= 0) return; for (auto& t : a.tap) if (t.delay) { float p = past[q][(n - t.delay) & (LONG - 1)] * k; wet[0] += p * t.g[0]; wet[1] += p * t.g[1]; } };
      sum(e.set[e.now], e.mix); sum(e.set[e.now ^ 1], 1 - e.mix);
    }
    tone += (goalTone - tone) * .0005f; tail += (goalTail - tail) * .0005f; for (int c = 0; c < 2; c++) { soft[c] += (wet[c] - soft[c]) * (.18f + .5f * tone); out[c] += soft[c]; }
    // Trainee : huit lignes a retard qui se renvoient le son (matrice de Hadamard), nourries par les rebonds.
    float o[LINES], feed = (past[0][(n - 500) & (LONG - 1)] + past[1][(n - 500) & (LONG - 1)] * .6f) * .5f;
    for (int i = 0; i < LINES; i++) { Line& l = line[i]; keep[i] += (goal[i] - keep[i]) * .0005f; float y = l.b[(n - LEN(i)) & 4095]; l.lp += (y - l.lp) * (.12f + .55f * tone); o[i] = l.lp; }
    out[0] += (o[0] - o[2] + o[4] - o[6]) * tail; out[1] += (o[1] - o[3] + o[5] - o[7]) * tail;
    for (int s = 1; s < LINES; s *= 2) for (int i = 0; i < LINES; i += 2 * s) for (int j = i; j < i + s; j++) { float a = o[j], b = o[j + s]; o[j] = a + b; o[j + s] = a - b; }
    for (int i = 0; i < LINES; i++) line[i].b[n & 4095] = o[i] * .35355339f * keep[i] + feed * (i & 1 ? 1.f : .9f) + (i & 1 ? wet[1] : wet[0]) * .35f;
  }
};

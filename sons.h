// Sons du menu. Ils sont fabriques comme sur la borne : une des 8 petites formes d'onde de sa puce (lues dans pacman.zip),
// dont la hauteur et le volume changent 60 fois par seconde. Un fichier du dossier "sons" remplace le son du meme nom.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

struct Sounds {
  enum Id { MOVE, CHANGE, OK, BACK, ERR, PLAYER, LINKED, TICK, GO, COUNT };
  static const wchar_t* file(int i) { static const wchar_t* const n[COUNT] = {L"deplacer", L"changer", L"valider", L"retour", L"erreur", L"joueur", L"connecte", L"compte", L"reprise"}; return n[i]; }
  std::vector<int16_t> pcm[COUNT];                 // stereo, 44100 Hz
  std::vector<int16_t> other;                      // deplacer, une fois sur deux : le jeu alterne lui aussi deux bruits de pastille

  struct Note { int wave; double from, to; int loud, fade, frames; }; // hauteur en Hz, volume de 0 a 15, duree en 60e de seconde
  static std::vector<int16_t> synth(const uint8_t* rom, const std::vector<Note>& notes) {
    std::vector<int16_t> o; double ph = 0;
    for (auto& n : notes) for (int f = 0; f < n.frames; f++) {
      double k = n.frames > 1 ? (double)f / (n.frames - 1) : 0, hz = n.from + (n.to - n.from) * k; int vol = (int)(n.loud + (n.fade - n.loud) * k + .5);
      double mean = 0; for (int i = 0; i < 32; i++) mean += (rom[n.wave * 32 + i] & 15) / 32.;
      for (int i = 0; i < 735; i++) { ph += hz * 32 / 44100; while (ph >= 32) ph -= 32; int16_t v = (int16_t)(((rom[n.wave * 32 + (int)ph] & 15) - mean) * vol * 60); o.push_back(v); o.push_back(v); }
    }
    return o;
  }
  void make(const uint8_t* rom) {
    pcm[MOVE] = synth(rom, {{0, 620, 700, 8, 3, 3}});
    pcm[CHANGE] = synth(rom, {{0, 520, 560, 9, 7, 2}, {0, 780, 840, 9, 2, 4}});
    pcm[OK] = synth(rom, {{2, 392, 392, 10, 8, 3}, {2, 523, 523, 10, 8, 3}, {2, 784, 784, 11, 1, 10}});
    pcm[BACK] = synth(rom, {{2, 587, 500, 10, 7, 4}, {2, 392, 300, 9, 1, 8}});
    pcm[ERR] = synth(rom, {{1, 170, 150, 12, 9, 6}, {1, 150, 150, 0, 0, 3}, {1, 140, 110, 12, 1, 12}});
    pcm[PLAYER] = synth(rom, {{0, 880, 880, 9, 3, 6}, {0, 1175, 1175, 9, 1, 12}});
    pcm[LINKED] = synth(rom, {{2, 392, 392, 10, 6, 5}, {2, 494, 494, 10, 6, 5}, {2, 587, 587, 10, 6, 5}, {2, 784, 784, 11, 5, 7}, {2, 988, 988, 11, 1, 18}});
  }
  // Fichier WAV (8, 16, 24 ou 32 bits, mono ou stereo) converti en 44100 Hz stereo ; 10 secondes au plus.
  static bool wav(const std::vector<uint8_t>& b, std::vector<int16_t>& out) {
    auto u = [&](size_t o, int n) { uint32_t v = 0; for (int i = 0; i < n; i++) v |= (uint32_t)b[o + i] << 8 * i; return v; };
    if (b.size() < 12 || memcmp(b.data(), "RIFF", 4) || memcmp(b.data() + 8, "WAVE", 4)) return false;
    int type = 0, ch = 0, bits = 0; uint32_t rate = 0;
    for (size_t o = 12; o + 8 <= b.size();) {
      size_t len = u(o + 4, 4), at = o + 8; if (len > b.size() - at) len = b.size() - at;
      if (!memcmp(&b[o], "fmt ", 4) && len >= 16) { type = (int)u(at, 2); ch = (int)u(at + 2, 2); rate = u(at + 4, 4); bits = (int)u(at + 14, 2); if (type == 0xFFFE && len >= 26) type = (int)u(at + 24, 2); }
      else if (!memcmp(&b[o], "data", 4)) {
        bool ok = (type == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) || (type == 3 && bits == 32);
        if (!ok || ch < 1 || ch > 8 || rate < 4000 || rate > 192000) return false;
        size_t size = bits / 8, n = len / (size * ch); if (!n) return false;
        auto get = [&](size_t i, int c) -> double { size_t p = at + (i * ch + c) * size; if (type == 3) { float f; memcpy(&f, &b[p], 4); return f > 1 ? 1 : f > -1 ? f : f <= -1 ? -1 : 0; } if (bits == 8) return (b[p] - 128) / 128.; return (int32_t)(u(p, (int)size) << (32 - bits)) / 2147483648.; };
        size_t m = (size_t)((double)n * 44100 / rate); if (m > 441000) m = 441000; out.clear();
        for (size_t i = 0; i < m; i++) { double x = (double)i * rate / 44100; size_t a = (size_t)x, e = a + 1 < n ? a + 1 : a; if (a >= n) break; for (int c = 0; c < 2; c++) { int k = c < ch ? c : 0; out.push_back((int16_t)((get(a, k) + (get(e, k) - get(a, k)) * (x - a)) * 32767)); } }
        return !out.empty();
      }
      o = at + len + (len & 1);
    }
    return false;
  }
};

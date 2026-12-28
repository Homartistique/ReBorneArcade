// Partie a deux synchronisee : chaque PC fait tourner le meme jeu et n'envoie que les directions. L'entree de l'ami est
// predite puis, si elle etait fausse, on revient en arriere et on rejoue les images concernees.
#pragma once
#include <vector>
#include <cstdint>
#include <cstring>
#include <cmath>
#include "game.h"

struct Session {
  static constexpr int AHEAD = 15, RING = 128;
  Game* g; int me = 0, frame = 0, theirs = -1, last = -1, acked = -1, redo = 0; // theirs, last : derniere entree connue de l'ami, et ecrite ici
  int delay = 2;                                  // retard volontaire de nos touches, en images : regle selon le reseau
  double errY = 0, errX = 0; long jumps = 0; double worst = 0; // ecart d'affichage du joueur distant, resorbe en douceur
  uint8_t in[2][RING] = {}, used[RING] = {};
  std::vector<Game::Save> saves; bool desync = false;
  int hashFrame = -1, theirHashFrame = -1; uint32_t hashes[8] = {}, theirHash = 0; int hashAt[8];
  int remoteFrame = 0, overSince = -1, finalScore[2] = {}; double lead = 0, theirLead = 0; long rollbacks = 0;

  int calls = 0, skips = 0; void pord() { if (!me) calls = 6; } void pass() { skips = 6; } // pass : demande a passer l'intermede
  Session(Game* game, int player) : g(game), me(player), saves(AHEAD + 4) { redo = 1 << 30; for (int& h : hashAt) h = -1; }

  static uint32_t digest(const Game::Save& s) { uint32_t h = 2166136261u; const uint8_t* p = s.m + offsetof(namco_t, main_ram); for (int i = 0; i < 0x400; i++) h = (h ^ p[i]) * 16777619u; p = s.m + offsetof(namco_t, video_ram); for (int i = 0; i < 0x400; i++) h = (h ^ p[i]) * 16777619u; return h; }
  Game::Save& slot(int f) { return saves[f % (AHEAD + 4)]; }

  // Joue une image ; faux s'il faut attendre l'ami.
  bool step(uint8_t mine) {
    replay();
    if (frame - theirs > AHEAD) return false;
    while (last < frame + delay) in[me][++last % RING] = mine | (calls ? Pord::KEY : 0) | (skips ? Game::SKIP : 0);
    if (calls) calls--; if (skips) skips--;
    simulate(); errY *= .82; errX *= .82; return true;
  }
  void simulate() {
    int o = !me; uint8_t guess = theirs < 0 ? 0 : in[o][(frame <= theirs ? frame : theirs) % RING];
    used[frame % RING] = guess; g->save(slot(frame));
    // image confirmee : on garde une empreinte par seconde pour verifier que les deux PC sont d'accord
    uint8_t a = me ? guess : in[0][frame % RING], b = me ? in[1][frame % RING] : guess;
    g->duoFrame(a, b); frame++;
    if (g->over()) { if (overSince < 0) { overSince = frame; finalScore[0] = g->result(0); finalScore[1] = g->result(1); } } else overSince = -1;
  }
  void replay() {
    if (redo < frame) {
      rollbacks++; namco_sound_t& snd = g->m->sound; static float buf[NAMCO_MAX_AUDIO_SAMPLES], split[3][NAMCO_MAX_AUDIO_SAMPLES]; int pos = snd.sample_pos; memcpy(buf, snd.sample_buffer, sizeof buf); memcpy(split, snd.split, sizeof split);
      int to = frame; auto old = g->duo.s.shown[g->duo.entity(!me)]; g->load(slot(redo)); frame = redo; bool was = g->silent; g->silent = true;
      bool video = g->m->no_video; g->m->no_video = true; while (frame < to) simulate(); g->m->no_video = video;
      auto& now = g->duo.s.shown[g->duo.entity(!me)]; int dy = old.y - now.y, dx = old.x - now.x;
      if (dy || dx) { jumps++; double d = abs(dy) + abs(dx); if (d > worst && d < 40) worst = d; }
      if (!old.on || !now.on || abs(dy) > 40 || abs(dx) > 40) errY = errX = 0; else { errY += dy; errX += dx; }
      if (fabs(errY) + fabs(errX) > 40) errY = errX = 0;
      g->silent = was; snd.sample_pos = pos; memcpy(snd.sample_buffer, buf, sizeof buf); memcpy(snd.split, split, sizeof split);
    }
    redo = 1 << 30; confirm();
  }
  void confirm() { // l'etat au debut de l'image f est definitif si toutes les entrees < f sont connues
    int f = (theirs + 1 < frame - 1 ? theirs + 1 : frame - 1); f -= f % 60;
    if (f > hashFrame && f > 0 && f > frame - AHEAD - 3) { hashFrame = f; int k = f / 60 % 8; hashAt[k] = f; hashes[k] = digest(slot(f)); }
    if (theirHashFrame > 0 && hashAt[theirHashFrame / 60 % 8] == theirHashFrame && hashes[theirHashFrame / 60 % 8] != theirHash) desync = true;
  }
  bool finished() const { return overSince >= 0 && theirs >= overSince; }

  static void w32(std::vector<uint8_t>& b, uint32_t v) { for (int i = 0; i < 4; i++) b.push_back((uint8_t)(v >> 8 * i)); }
  static uint32_t r32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
  // [image][recu jusqu'a][premiere entree][nombre][image d'empreinte][empreinte][avance x16][entrees...]
  void write(std::vector<uint8_t>& b) {
    int first = acked + 1; if (first < last - 63) first = last - 63; if (first < 0) first = 0; int n = last - first + 1;
    w32(b, frame); w32(b, theirs); w32(b, first); b.push_back((uint8_t)n); w32(b, hashFrame > 0 ? hashFrame : 0); w32(b, hashFrame > 0 ? hashes[hashFrame / 60 % 8] : 0);
    int l = (int)(lead * 16); if (l > 32000) l = 32000; if (l < -32000) l = -32000; b.push_back((uint8_t)l); b.push_back((uint8_t)(l >> 8));
    for (int f = first; f <= last; f++) b.push_back(in[me][f % RING]);
  }
  bool read(const uint8_t* p, int len, double transit) { // transit : trajet estime, en images
    if (len < 23) return false;
    int rf = (int)r32(p), ack = (int)r32(p + 4), first = (int)r32(p + 8), n = p[12], hf = (int)r32(p + 13);
    if (len != 23 + n || n > 64 || rf < 0 || first < 0 || first > (1 << 28) || rf > (1 << 28) || ack > last || rf > last + AHEAD + 2) return false;
    if (ack > acked) acked = ack;
    if (rf >= remoteFrame) { remoteFrame = rf; lead += (frame - (rf + transit) - lead) * .1; theirLead = (int16_t)(p[21] | p[22] << 8) / 16.0; }
    if (hf > theirHashFrame && hf % 60 == 0) { theirHashFrame = hf; theirHash = r32(p + 17); }
    for (int i = 0; i < n; i++) {
      int f = first + i; if (f != theirs + 1) continue; if (f > frame + 60) break;
      uint8_t v = p[23 + i] & (15 | Game::SKIP | (me ? Pord::KEY : 0)); in[!me][f % RING] = v; theirs = f; if (f < frame && used[f % RING] != v && f < redo) redo = f;
    }
    return true;
  }
  // Celui qui est en avance ralentit un peu.
  double pace() const { double d = (lead - theirLead) / 2; return d > 6 ? .90 : d > .5 ? 1 - .008 * d : 1; }
};

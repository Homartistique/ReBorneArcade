// F10, en ligne. Une surprise : a decouvrir en jouant.
#pragma once
#include <cstdint>

struct Pord {
  static constexpr uint8_t KEY = 0x10;
  static constexpr uint32_t RGB = 0x8CFF66;
  enum Stage : uint8_t { NONE, INTRO, ROUND, RESULT };
  // Moments de l'animation, en images de la borne.
  enum { SHOW = 30, EACH = 42, LEAVE = 235, GONE_ = 275, SLIDE = 315, COME = 325, HERE = 400, SAY = 415, POINT = 535, INTRO_END = 760, RESULT_END = 150, AWAY = 180, AGAIN = 300 };
  static constexpr int CHANCES = 3;
  uint8_t held = 0, armed = 0;
  uint8_t stage = NONE, who = 0, keep = 0;
  uint8_t live = 0, caught = 0, scared = 0, half = 0, lost = 0;
  uint16_t t = 0, away = 0, fear = 0;
  bool round() const { return stage == ROUND || stage == RESULT; }
  bool frozen() const { return stage == INTRO || stage == RESULT; }
  void draw_lots(uint32_t h) { static const uint8_t two[6] = {3, 5, 9, 6, 10, 12}; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; who = h >> 8 & 1; keep = two[(h >> 16) % 6]; }
};

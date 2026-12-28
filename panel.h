// Boutons de la fenetre, onglet de reglages et confirmation. Dimensions en pixels logiques, s = agrandissement de l'ecran.
#pragma once
#include "glass.h"
#include "lang.h"
#include "ui.h"

struct Settings { float bright = .5f, volume = .8f; int theme = 0, audio = 0; bool shy = true; float blur = .5f; bool smart = true; int neon = 1; bool quick = false, moves = true; int fps = 0; int lang = 0; int heard() const { return quick ? 0 : audio; } }; // lang : 0 automatique, sinon numero de Lang + 1 ; fps : limite d'images par seconde, 0 = celle de l'ecran ; quick : mode performance, moves : animations de la fenetre ; theme : 0 automatique, 1 clair, 2 sombre ; audio : 0 normal, 1 3D, 2 3D acoustique

struct Interface {
  enum Hit { NONE, GEAR, FULL, MINI, CLOSE, BRIGHT, THEME, BLUR, SMART, NEON0, NEON1, NEON2, VOLUME, AUDIO, FPS, LANG0, LANG1, QUICK, MOVES, SHY, SWAP, KEY0, KEY7 = KEY0 + 7, NO, YES, NEVER, UPDATE, INSIDE, COUNT };
  static constexpr float PW = 336, PH = 637, EDGE = 14, TOP = 12, BAR = 40;
  Settings set; float s = 1, day = 0, blur = .5f; Spring pill; bool full = false; std::wstring caps[2][4]; int listen = -1, hot = NONE, drag = NONE, choice = NO; bool spatial = true; int hz = 60; /* images par seconde de l'ecran */ static constexpr int SLOW = 30; int limit() const { return set.fps > 0 && set.fps < hz ? std::max(SLOW, set.fps) : hz; }
  void limitTo(float v) { int top = std::max(hz, SLOW + 1), n = (int)std::lround(SLOW + (top - SLOW) * v); for (int k : {60, 75, 90, 120, 144}) if (k < top && std::abs(n - k) * 40 < top - SLOW) n = k; set.fps = n >= top ? 0 : n; }
  Spring open, ask; std::wstring question, detail, news, action; int kind = 0; /* sorte de question, voir Menu::question ; news et action : ligne des mises a jour */ int gk = 2, gx = 0, gy = 0; /* agrandissement et place de l'image du jeu */ float glow[COUNT] = {}; Spring knob, fast, flow; double t = 0;
  bool opened() const { return open.to > 0; } bool asking() const { return ask.to > 0; }
  void show(bool on) { open.to = on; if (!on) listen = -1; }
  void confirm(const std::wstring& q, const std::wstring& d, int k = 0, int first = NO) { question = q; detail = d; kind = k; ask.to = 1; choice = first; }

  struct Box { float x, y, w, h; int id; bool in(float a, float b) const { return a >= x && b >= y && a < x + w && b < y + h; } };
  std::vector<Box> boxes; // zones sensibles, de la derniere a la premiere
  int at(int x, int y) const { for (size_t i = boxes.size(); i--;) if (boxes[i].in((float)x, (float)y)) return boxes[i].id; return NONE; }
  // Valeur d'un curseur pour la souris en x.
  float slide(int id, int x) const { for (auto& b : boxes) if (b.id == id) return clamp01((x - b.x - b.h / 2) / (b.w - b.h)); return 0; }

  void step(float dt) {
    t += dt; open.step(dt, 330, open.to ? 27 : 36); ask.step(dt, 360, 34); pill.to = set.quick ? 0.f : (float)set.neon; pill.step(dt, 420, 34); knob.to = set.shy && !set.quick ? 0 : 1; knob.step(dt, 420, 34); fast.to = set.quick; fast.step(dt, 420, 34); flow.to = set.moves && !set.quick; flow.step(dt, 420, 34);
    for (int i = 0; i < COUNT; i++) { float to = hot == i || drag == i || (i == GEAR && opened()) || (asking() && choice == i) ? 1.f : 0.f; glow[i] += (to - glow[i]) * std::min(1.f, dt * 16); if (std::fabs(to - glow[i]) < .004f) glow[i] = to; }
  }
  // Resume de tout ce qui se voit : tant qu'il ne change pas, inutile de redessiner.
  uint64_t key() const {
    uint64_t v = 1469598103934665603ull; auto add = [&](uint64_t x) { v = (v ^ x) * 1099511628211ull; }; auto real = [&](float f) { add((uint64_t)(int64_t)std::lround(f * 2048)); };
    real(open.v); real(ask.v); for (int i = GEAR; i <= CLOSE; i++) real(glow[i]); add(full); add(ask.to > 0); if (open.v == 0) return v;
    for (float f : glow) real(f); for (float f : {pill.v, knob.v, fast.v, flow.v, set.bright, set.volume, blur, listen >= 0 ? std::sin((float)t * 6) : 0.f}) real(f); for (int i : {limit(), hz, set.lang, Lang::now(), set.theme, set.audio, (int)set.smart, listen}) add(i); for (auto& p : caps) for (auto& w : p) for (wchar_t c : w) add(c); for (wchar_t c : news + action) add(c); return v;
  }
  uint32_t ink() const { return day > .5f ? 0x1C1B20 : 0xFFFFFF; }

  // Dessine tout dans le rectangle x,y,w,h de c (la fenetre). radius : ses coins.
  void draw(Canvas& c, int x, int y, int w, int h, float radius, float fade = 1) {
    const float whole = s, fit = std::min(1.f, h / ((PH + 14) * s)); s *= 1 + (fit - 1) * smooth(open.v); // fenetre trop basse : l'onglet ouvert se reduit pour tenir en entier
    boxes.clear(); float right = x + w - EDGE * s, top = y + TOP * s, bw = 4 * 36 * s + 8 * s, o = std::max(0.f, open.v), q = clamp01(ask.v); const uint32_t I = ink();
    // Le verre de la barre s'etire pour devenir l'onglet.
    float pw = bw + (PW * s - bw) * o, ph = BAR * s + (PH * s - BAR * s) * o, grow = 6 * s * std::min(1.f, o), px = right + grow - pw, py = top - grow, pr = (20 + 2 * std::min(1.f, o)) * s;
    bar.curve = 2 + (Glass::SQUIRCLE - 2) * std::min(1.f, o);
    pane(c, bar, px, py, pw, ph, pr, .38f + .22f * std::min(1.f, o), fade); if (o > .5f) add(px, py, pw, ph, INSIDE);
    static const Icon::Id icons[] = {Icon::GEAR, Icon::EXPAND, Icon::MINUS, Icon::CROSS};
    for (int i = 0; i < 4; i++) {
      float cx = right - bw + (4 + 18 + 36 * i) * s, cy = top + BAR * s / 2, g = glow[GEAR + i]; c.round(cx - 16 * s, cy - 16 * s, 32 * s, 32 * s, 16 * s, i == 3 && g > 0 ? 0xFF453A : I, g * (i == 3 ? .9f : .16f) * fade);
      Icon::pixels(c, i == 1 && full ? Icon::SHRINK : icons[i], cx, cy, s, i == 3 && g > .5f ? 0xFFFFFF : I, (.78f + .22f * g) * fade); add(cx - 18 * s, top, 36 * s, BAR * s, GEAR + i);
    }
    float a = smooth((o - .55f) / .45f) * fade; if (a > 0) { c.clip(px + 2 * s, py, pw - 4 * s, ph - 2 * s); content(c, right + 6 * s - PW * s, top - 6 * s, a); c.unclip(); }
    if (q > 0) card(c, x, y, w, h, radius, q);
    s = whole;
  }

private:
  Glass bar; std::vector<uint32_t> under, before; float made[8] = {};
  void add(float x, float y, float w, float h, int id) { boxes.push_back({x, y, w, h, id}); }
  // Morceau de verre pose sur ce qui est deja dessine.
  void pane(Canvas& c, Glass& g, float fx, float fy, float fw, float fh, float r, float veil, float fade, float dayness = -1) {
    if (set.quick) { c.round(fx, fy, fw, fh, r, day > .5f ? 0xF1F1F5 : 0x1D1D23, fade, 0, g.curve); return; } // mode performance : un fond uni et opaque
    int x = (int)std::lround(fx), y = (int)std::lround(fy), w = (int)std::lround(fw), h = (int)std::lround(fh); if (w < 4 || h < 4) return; under.resize((size_t)w * h);
    if (day > .3f && dayness < 0) for (int i = 1; i <= 5; i++) c.round(fx - i * s, fy + (2 - i) * s + 2 * s, fw + 2 * i * s, fh + 2 * i * s, r + i * s, 0x20203A, .022f * fade * day, 0, g.curve);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { int X = std::min(c.w - 1, std::max(0, x + i)), Y = std::min(c.h - 1, std::max(0, y + j)); under[(size_t)j * w + i] = c.p[(size_t)Y * c.w + X]; }
    // Meme fond et memes reglages qu'a l'image d'avant : le verre est deja pret.
    const float now[8] = {(float)w, (float)h, r, veil, day, g.curve, fx - x, s}; bool kept = under == before && std::equal(now, now + 8, made); if (!kept) { before = under; std::copy(now, now + 8, made);
    g.bevel = 15; g.bend = 20; g.veil = veil; g.day = dayness < 0 ? day : dayness; g.prepare(w, h, s, std::min(r, h / 2.f)); g.source(under.data(), w, h, s, 2.2f); g.render(); }
    for (int j = 0; j < h; j++) { int Y = y + j; if (Y < 0 || Y >= c.h) continue; for (int i = 0; i < w; i++) { int X = x + i; uint32_t v = g.out[(size_t)j * w + i]; if (X < 0 || X >= c.w || !(v >> 24)) continue; uint32_t& d = c.p[(size_t)Y * c.w + X]; if (fade < 1) v = Glass::mul(v, (int)(255 * fade)); uint32_t k = v >> 24; d = k == 255 ? v : v + Glass::mul(d, 255 - k); } }
  }
  void slider(Canvas& c, float x, float y, float w, float v, Icon::Id icon, int id, float a, bool free = true) {
    const float H = 42 * s; c.round(x, y, w, H, H / 2, ink(), (day > .5f ? .11f : .13f) * a); float f = H + (w - H) * v;
    if (day > .5f) c.round(x, y + 1.5f * s, f, H, H / 2, 0x000020, .10f * a);
    c.round(x, y, f, H, H / 2, 0xFFFFFF, (.86f + .14f * glow[id]) * a); Icon::draw(c, icon, x + H / 2, y + H / 2, s, 0x26252B, .9f * a); if (free) add(x, y, w, H, id);
  }
  void knobButton(Canvas& c, float x, float y, Icon::Id icon, int id, float a, bool free = true) { const float D = 42 * s; if (day > .5f) c.round(x, y + 1.5f * s, D, D, D / 2, 0x000020, .10f * a); c.round(x, y, D, D, D / 2, 0xFFFFFF, (.86f + .14f * glow[id]) * a); Icon::draw(c, icon, x + D / 2 + (icon == Icon::SPEAKER ? -1.5f * s : icon == Icon::ECHO ? -.5f * s : 0), y + D / 2, icon == Icon::ECHO ? s * .92f : s, 0x26252B, .92f * a); if (free) add(x, y, D, D, id); }
  void content(Canvas& c, float x, float y, float a) {
    const uint32_t I = ink(); const float L = 20 * s, R = (PW - 20) * s; auto T = [&](const std::wstring& m, float px, float py, float size, float k, int al = 0, bool b = false) { c.text(b ? bold() : medium(), size * s, m, x + px, y + py * s, I, a * k, al); };
    T(tr(L"Réglages"), L, 32, 16.5f, 1, 0, true);
    const wchar_t *const theme[] = {tr(L"Fond automatique"), tr(L"Fond clair"), tr(L"Fond sombre")}, *const audio[] = {tr(L"Son normal"), tr(L"Son 3D"), tr(L"Son 3D acoustique")}; static const Icon::Id ti[] = {Icon::AUTO, Icon::SUN, Icon::MOON}, ai[] = {Icon::SPEAKER, Icon::SPACE, Icon::ECHO};
    const bool glass = !set.quick; const float dull = glass ? 1 : .4f; // mode performance : fond opaque, donc ni opacite ni flou a regler
    T(theme[set.theme], L, 66, 13.5f, .95f); T(std::wstring(tr(L"Opacité ")) + std::to_wstring(glass ? (int)std::lround((1 - set.bright) * 100) : 100) + L"\u00A0%", R, 66, 13.5f, .62f * dull, 2);
    slider(c, x + L, y + 75 * s, 244 * s, glass ? set.bright : 0, Icon::SUN, BRIGHT, a * dull, glass); knobButton(c, x + R - 42 * s, y + 75 * s, ti[set.theme], THEME, a);
    T(set.smart && glass ? tr(L"Flou automatique") : tr(L"Flou"), L, 138, 13.5f, .95f * dull); T(!glass ? std::wstring(tr(L"Coupé")) : blur < .015f ? std::wstring(tr(L"Net")) : std::to_wstring((int)std::lround(blur * 100)) + L"\u00A0%", R, 138, 13.5f, .62f * dull, 2);
    slider(c, x + L, y + 147 * s, 244 * s, glass ? blur : 0, Icon::DROP, BLUR, a * dull, glass); knobButton(c, x + R - 42 * s, y + 147 * s, Icon::WAND, SMART, a * (!glass ? .4f : set.smart ? 1 : .55f), glass);
    T(audio[set.heard()], L, 210, 13.5f, .95f); T(set.volume <= 0 ? std::wstring(tr(L"Coupé")) : std::to_wstring((int)std::lround(set.volume * 100)) + L"\u00A0%", R, 210, 13.5f, .62f, 2);
    slider(c, x + L, y + 219 * s, 244 * s, set.volume, Icon::NOTE, VOLUME, a); knobButton(c, x + R - 42 * s, y + 219 * s, ai[set.heard()], AUDIO, a * (set.quick ? .4f : 1), !set.quick);
    const float full = a; a *= set.quick ? .4f : 1; T(tr(L"Néon"), L, 294, 13.5f, .95f); const wchar_t* const level[] = {tr(L"Coupé"), tr(L"Doux"), tr(L"Fort")}; float nw = 70 * s, nx = x + R - 3 * nw, ny = y + 274 * s; c.round(nx, ny, 3 * nw, 30 * s, 15 * s, I, (day > .5f ? .11f : .13f) * a); c.round(nx + 2 * s + pill.v * nw, ny + 2 * s, nw - 4 * s, 26 * s, 13 * s, 0xFFFFFF, .92f * a);
    for (int i = 0; i < 3; i++) { float on = clamp01(1 - std::fabs(pill.v - i)); c.text(medium(), 12.5f * s, level[i], nx + (i + .5f) * nw, ny + 19.5f * s, on > .5f ? 0x26252B : I, a * (on > .5f ? .95f : .7f + .3f * glow[NEON0 + i]), 1); if (!set.quick) add(nx + i * nw, ny, nw, 30 * s, NEON0 + i); }  a = full;
    for (int p = 0; p < 2; p++) {
      float cx = p ? R - 57 * s : L + 57 * s; T(p ? tr(L"Joueur 2") : tr(L"Joueur 1"), cx, 330, 13.5f, .95f, 1);
      static const float at[4][2] = {{0, 0}, {-1, 1}, {0, 1}, {1, 1}}; // haut, gauche, bas, droite
      for (int k = 0; k < 4; k++) {
        int id = KEY0 + p * 4 + k; float D = 34 * s, kx = x + cx + at[k][0] * 38 * s - D / 2, ky = y + (341 + at[k][1] * 38) * s; bool on = listen == p * 4 + k; c.round(kx, ky, D, D, 9 * s, I, (.10f + .10f * glow[id]) * a);
        if (on) c.round(kx - s, ky - s, D + 2 * s, D + 2 * s, 10 * s, 0x0A84FF, a * (.75f + .25f * std::sin((float)t * 6)), 2 * s); else c.round(kx, ky, D, D, 9 * s, I, .14f * a, s);
        std::wstring m = on ? L"…" : caps[p][k]; float size = m.size() > 4 ? 8.5f : m.size() > 2 ? 10.5f : 14.5f; c.text(medium(), size * s, m, kx + D / 2, ky + D / 2 + size * .36f * s, I, a * .95f, 1); add(kx, ky, D, D, id);
      }
    }
    float mx = x + PW * s / 2, my = y + 377 * s; c.round(mx - 17 * s, my - 17 * s, 34 * s, 34 * s, 17 * s, I, (.08f + .12f * glow[SWAP]) * a); Icon::draw(c, Icon::SWAP, mx, my, s * .9f, I, .85f * a); add(mx - 17 * s, my - 17 * s, 34 * s, 34 * s, SWAP);
    auto toggle = [&](const wchar_t* name, float ty, float v, int id, float k) { v = clamp01(v); float b = a * k, sx = x + R - 44 * s, sy = y + (ty - 18) * s; c.text(medium(), 13.5f * s, name, x + L, y + ty * s, I, b * .95f); c.round(sx, sy, 44 * s, 26 * s, 13 * s, I, .16f * (1 - v) * b); c.round(sx, sy, 44 * s, 26 * s, 13 * s, 0x0A84FF, v * b); c.round(sx + (2 + 18 * v) * s, sy + 2 * s, 22 * s, 22 * s, 11 * s, 0xFFFFFF, b); if (k > .9f) add(x + L, sy - 3 * s, R - L, 32 * s, id); };
    c.round(x + L, y + 428 * s, R - L, std::max(1.f, s), 0, I, .10f * a);
    { T(tr(L"Langue"), L, 453, 13.5f, .95f); const float w = 150 * s, H = 26 * s, sx = x + R - w, sy = y + 435 * s, m = sy + H / 2; c.round(sx, sy, w, H, H / 2, I, (day > .5f ? .11f : .13f) * a); c.text(medium(), 12.5f * s, set.lang ? Lang::name(set.lang - 1) : tr(L"Automatique"), sx + w / 2, sy + 17.5f * s, I, .95f * a, 1);
      for (int i = 0; i < 2; i++) { float q = i ? 1 : -1, u = sx + (i ? w - 13 * s : 13 * s); if (glow[LANG0 + i] > 0) c.round(u - 11 * s, m - 11 * s, 22 * s, 22 * s, 11 * s, I, .16f * glow[LANG0 + i] * a); Icon::draw(c, i ? Icon::NEXT : Icon::PREV, u + q * .5f * s, m, s, I, .85f * a); add(i ? sx + w / 2 : sx, sy - 3 * s, w / 2, 32 * s, LANG0 + i); } }
    toggle(tr(L"Mode performance"), 485, fast.v, QUICK, 1); { const bool free = hz > SLOW + 1; const float b = a * (free ? 1 : .4f); /* ecran a 30 Hz ou moins : rien a limiter, le curseur est grise */ T(tr(L"Images par seconde"), L, 517, 13.5f, free ? .95f : .38f); const float w = 118 * s, H = 24 * s, sx = x + R - w, sy = y + 500 * s, f = H + (w - H) * (free ? clamp01((limit() - SLOW) / (float)(hz - SLOW)) : 1); T(std::to_wstring(limit()), R - w - 10 * s, 517, 13.5f, free ? .62f : .25f, 2);
      c.round(sx, sy, w, H, H / 2, I, (day > .5f ? .11f : .13f) * b); if (day > .5f) c.round(sx, sy + 1.5f * s, f, H, H / 2, 0x000020, .10f * b); c.round(sx, sy, f, H, H / 2, 0xFFFFFF, (.86f + .14f * glow[FPS]) * b); if (free) add(sx, sy, w, H, FPS); }
    toggle(tr(L"Animations de la fenêtre"), 549, flow.v, MOVES, 1 - .65f * clamp01(fast.v)); toggle(tr(L"Visible sur les captures d'écran"), 581, knob.v, SHY, 1 - .65f * clamp01(fast.v));
    T(news, L, 613, 13.5f, .95f); float uw = 84 * s, ux = x + R - uw, uy = y + 593 * s; bool can = !action.empty(); c.round(ux, uy, uw, 30 * s, 15 * s, I, (.13f + .10f * (can ? glow[UPDATE] : 0)) * a); c.text(medium(), 12.5f * s, can ? action : L"…", ux + uw / 2, uy + 19.5f * s, I, .95f * a, 1); if (can) add(ux, uy, uw, 30 * s, UPDATE);
  }
  void card(Canvas& c, int x, int y, int w, int h, float radius, float q) {
    c.round((float)x, (float)y, (float)w, (float)h, radius, 0x000000, .62f * q, 0, Glass::SQUIRCLE); add((float)x, (float)y, (float)w, (float)h, INSIDE);
    if (asking() && (kind < 2 || kind == 4)) for (int i = 0; i < 2; i++) add((float)(gx + (i ? 128 : 40) * gk), (float)(gy + 149 * gk), 60.f * gk, 24.f * gk, i ? NO : YES); if (asking() && kind == 1) add((float)(gx + 40 * gk), (float)(gy + 173 * gk), 148.f * gk, 20.f * gk, NEVER); // la question elle-meme est dessinee par Menu::question
  }
};

// Aspiration, comme sur Mac : src (w x h, placee en sx,sy) coule vers le point tx,ty. t : 0 en place, 1 avalee.
inline void genie(Canvas& o, const uint32_t* src, int w, int h, int sx, int sy, float tx, float ty, float tw, float t) {
  std::fill(o.p, o.p + (size_t)o.w * o.h, 0u); bool up = ty < sy; auto Y = [&](float y) { return up ? sy + h - y : y - sy; }; // compte depuis le bord oppose a la cible
  float end = Y(ty), bend = smooth(t / .5f), top = end * easeInOut((t - .18f) / .82f), foot = h + (end - h) * easeInOut(t / .62f), fade = 1 - smooth((t - .82f) / .18f); if (foot - top < 1) return;
  spread(o.h, 32, [&](int from, int to) { for (int y = from; y < to; y++) {
    float d = Y(y + .5f); if (d < top || d >= foot) continue; float v = (d - top) / (foot - top) * h; int row = std::min(h - 1, std::max(0, (int)v)); if (up) row = h - 1 - row;
    float q = smooth(d / end) * bend, l = sx + (tx - tw / 2 - sx) * q, r = sx + w + (tx + tw / 2 - sx - w) * q, k = w / std::max(1.f, r - l); const uint32_t* a = src + (size_t)row * w; int x0 = std::max(0, (int)std::ceil(l)), x1 = std::min(o.w, (int)r);
    for (int x = x0; x < x1; x++) { float u = (x + .5f - l) * k - .5f; int i = std::max(0, std::min(w - 1, (int)u)), j = std::min(w - 1, i + 1); uint32_t f = (uint32_t)(clamp01(u - i) * 256), p = a[i], z = a[j], m = Glass::lerp(p, z, f) | (((p >> 24) * (256 - f) + (z >> 24) * f) >> 8) << 24; o.p[(size_t)y * o.w + x] = fade < 1 ? Glass::mul(m, (int)(255 * fade)) : m; }
  } });
}

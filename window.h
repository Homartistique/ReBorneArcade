// Fenetre sans cadre, en verre : fond pris derriere elle, animations (plein ecran, taille, aspiration vers la barre des taches), deplacement.
#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <uiautomationclient.h>
#include "glass.h"
#include "panel.h"
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x11
#endif

// Une image que Windows affiche avec la transparence de chaque point.
struct Surface {
  HDC dc = 0; HBITMAP bmp = 0; Canvas c;
  void size(int w, int h) { if (c.w == w && c.h == h && dc) return; free(); BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; dc = CreateCompatibleDC(0); bmp = CreateDIBSection(0, &b, DIB_RGB_COLORS, (void**)&c.p, 0, 0); if (bmp) SelectObject(dc, bmp); c.w = w; c.h = h; }
  void free() { if (dc) DeleteDC(dc); if (bmp) DeleteObject(bmp); dc = 0; bmp = 0; c = Canvas(); }
  void show(HWND h) { HDC d = GetDC(h); BitBlt(d, 0, 0, c.w, c.h, dc, 0, 0, SRCCOPY); ReleaseDC(h, d); GdiFlush(); }
};
#include "neon.h"
struct Picture { const uint32_t *game, *strip; int stripW; const uint32_t* ask = nullptr; Neon* fx = nullptr; };   // game : 224x288, noir = transparent, octet haut = transparence ; strip : texte de 8 points de haut

struct View {
  HWND h = 0; float s = 1, day = 0, veil = .5f, blur = .5f; volatile float behind = 0, busy_ = 0; int w = 0, ht = 0; bool live = true, full = false; Interface ui;
  int bar() const { return px(60); } int pad() const { return px(18); } int px(float v) const { return (int)std::lround(v * s); }
  bool ready() const { return h && main.c.p; } bool busy() const { return anim != STILL; } float corner() const { return full ? 0 : 22 * s; }
  void area(int W, int H, int& k, int& x, int& y) const { k = std::max(1, std::min((W - 2 * pad()) / 224, (H - bar() - pad()) / 288)); x = (W - 224 * k) / 2; y = bar() + std::max(0, (H - bar() - pad() - 288 * k) / 2); }
  void area(int& k, int& x, int& y) const { area(w, ht, k, x, y); }
  int wide(int k) const { return 224 * k + 2 * pad(); } int tall(int k) const { return 288 * k + bar() + pad(); }

  static HWND make(HINSTANCE i, const wchar_t* cls, const wchar_t* title, DWORD ex, DWORD style, RECT r) {
    HWND h = CreateWindowExW(ex, cls, title, style, r.left, r.top, r.right - r.left, r.bottom - r.top, 0, 0, i, 0);
    // Une zone de flou vide : Windows respecte alors la transparence de chaque point, sans rien flouter lui-meme.
    DWM_BLURBEHIND b{}; b.dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION; b.fEnable = TRUE; b.hRgnBlur = CreateRectRgn(0, 0, -1, -1); DwmEnableBlurBehindWindow(h, &b); DeleteObject(b.hRgnBlur);
    DWORD corner = 1, none = 0xFFFFFFFE; BOOL yes = TRUE; DwmSetWindowAttribute(h, 33, &corner, 4); DwmSetWindowAttribute(h, 34, &none, 4); DwmSetWindowAttribute(h, 3, &yes, 4); // coins, bord et animations sont les notres
    return h;
  }
  HWND create(HINSTANCE i, const wchar_t* cls, const wchar_t* title) {
    inst = i; HDC d = GetDC(0); s = std::max(1.f, GetDeviceCaps(d, LOGPIXELSX) / 96.f); ReleaseDC(0, d); ui.s = s; InitializeCriticalSection(&lock);
    RECT a; SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0); int k = best(a), W = wide(k), H = tall(k), x = (a.left + a.right - W) / 2, y = (a.top + a.bottom - H) / 2;
    WNDCLASSW o{}; o.lpfnWndProc = DefWindowProcW; o.hInstance = i; o.lpszClassName = L"PacManAnimation"; RegisterClassW(&o);
    h = make(i, cls, title, WS_EX_APPWINDOW, WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX, {x, y, x + W, y + H});
    sized(); wake = CreateEventW(0, FALSE, FALSE, 0); seek = CreateEventW(0, FALSE, TRUE, 0);
    thread[0] = CreateThread(0, 0, [](void* p) -> DWORD { ((View*)p)->watch(); return 0; }, this, 0, 0); if (thread[0]) SetThreadPriority(thread[0], THREAD_PRIORITY_BELOW_NORMAL);
    thread[1] = CreateThread(0, 0, [](void* p) -> DWORD { ((View*)p)->findButton(); return 0; }, this, 0, 0);
    return h;
  }
  void close() { stop = true; SetEvent(wake); SetEvent(seek); for (HANDLE& t : thread) if (t) { WaitForSingleObject(t, 700); CloseHandle(t); t = 0; } if (veilWindow) DestroyWindow(veilWindow); }
  static HRGN shapeRgn(int W, int H, float r) {
    if (r <= 0) return 0;
    int m = std::min(H / 2, (int)std::ceil(r) + 2);
    std::vector<uint8_t> buf(sizeof(RGNDATAHEADER) + (size_t)(2 * m + 1) * sizeof(RECT));
    auto* hd = (RGNDATAHEADER*)buf.data(); auto* rc = (RECT*)(hd + 1); int n = 0;
    auto row = [&](int y) {
      float nx, ny; int x = 0;
      while (x < W / 2 && Glass::edge(x + .5f, y + .5f, (float)W, (float)H, r, nx, ny) < -1.5f) x++;
      if (x < W - x) rc[n++] = {x, y, W - x, y + 1};
    };
    for (int y = 0; y < m; y++) row(y);
    if (H > 2 * m) rc[n++] = {0, m, W, H - m};
    for (int y = std::max(m, H - m); y < H; y++) row(y);
    *hd = {sizeof(RGNDATAHEADER), RDH_RECTANGLES, (DWORD)n, (DWORD)(n * sizeof(RECT)), {0, 0, W, H}};
    return ExtCreateRegion(0, (DWORD)(sizeof(RGNDATAHEADER) + n * sizeof(RECT)), (const RGNDATA*)buf.data());
  }
  void sized() {
    if (!h || IsIconic(h)) return; RECT r; GetClientRect(h, &r); if (r.right < 1 || r.bottom < 1 || (r.right == w && r.bottom == ht && shaped == full)) return; w = r.right; ht = r.bottom; shaped = full;
    SetWindowRgn(h, full ? 0 : shapeRgn(w, ht, corner()), FALSE); main.size(w, ht); plain.prepare(w, ht, s, corner()); plainFor = -1;
  }
  void look(float opacity, float dayness, float fog) { if (opacity == veil && dayness == day && fog == blur) return; EnterCriticalSection(&lock); veil = opacity; day = dayness; blur = fog; LeaveCriticalSection(&lock); ui.day = day; SetEvent(wake); }

  void paint(const Picture& p, float dt) {
    if (!main.c.p) return; if (anim != STILL) { animate(p, dt); if (anim != STILL) return; } if (IsIconic(h)) return;
    compose(p); main.show(h);
  }
  LRESULT hit(int sx, int sy) const { POINT p{sx, sy}; ScreenToClient(h, &p); int k, x, y; area(k, x, y); if (full || ui.asking() || ui.at(p.x, p.y) || pulled(p.x, p.y)) return HTCLIENT; return p.x >= x && p.y >= y && p.x < x + 224 * k && p.y < y + 288 * k ? HTCLIENT : HTCAPTION; }
  const wchar_t* cursor(bool hand) const { POINT p; GetCursorPos(&p); ScreenToClient(h, &p); if (hand && !pull) return IDC_HAND; int c = pull ? pull : pulled(p.x, p.y); return !c ? IDC_ARROW : c == 1 || c == 4 ? IDC_SIZENWSE : IDC_SIZENESW; }
  // Coins : la taille passe d'un agrandissement entier a l'autre, pour garder des points nets.
  int pulled(int x, int y) const { if (full || ui.asking() || ui.at(x, y)) return 0; int e = px(26); bool l = x < e, r = x >= w - e, t = y < e, b = y >= ht - e; return l && t ? 1 : r && t ? 2 : l && b ? 3 : r && b ? 4 : 0; }
  bool grab(int x, int y) { pull = pulled(x, y); if (pull) SetCapture(h); return pull != 0; }
  void drop() { if (pull) { pull = 0; if (GetCapture() == h) ReleaseCapture(); } }
  bool drag() {
    if (!pull) return false; if (busy()) return true; POINT p; GetCursorPos(&p); RECT r; GetWindowRect(h, &r); bool l = pull & 1, t = pull < 3; int a = std::max<int>((l ? r.right - p.x : p.x - r.left) - 2 * pad() + 112, 0) / 224, b = std::max<int>((t ? r.bottom - p.y : p.y - r.top) - bar() - pad() + 144, 0) / 288;
    int k = std::min(best(monitor(true)), std::max(least(), std::max(a, b))), c, i, j; area(c, i, j); if (k != c) { int W = wide(k), H = tall(k); RECT q{l ? r.right - W : r.left, t ? r.bottom - H : r.top, 0, 0}; q.right = q.left + W; q.bottom = q.top + H; stretch(q, false, .22f); }
    return true;
  }
  void fullscreen() { if (busy()) return; RECT r; GetWindowRect(h, &r); if (full) stretch(back, false, .42f); else { back = r; stretch(monitor(false), true, .42f); } }
  // Reduire et rouvrir : vrai si l'animation s'en charge.
  bool minimize() { if (busy() || IsIconic(h) || !main.c.p) return busy(); compose(last); suck(false); return true; }
  bool restore() { if (!IsIconic(h) || busy() || !main.c.p) return false; suck(true); return true; }
  void button() { SetEvent(seek); }

private:
  enum { STILL, STRETCH, OUT_, IN_ }; int anim = STILL; float at = 0, span = 1; RECT from{}, to{}, zone{}, back{}, target{}, home{}; HINSTANCE inst = 0; HWND veilWindow = 0; Surface main, over; Glass plain, big; bool bigOk = false, shaped = false; float plainFor = -1, plainDay = -1; int pull = 0;
  Picture last{}; std::vector<uint32_t> photo, shade, line; std::vector<uint8_t> mask, mask2;
  CRITICAL_SECTION lock; std::vector<uint32_t> front, feed; RECT feedAt{}; bool feedOk = false, fresh = false; int fw = 0; HANDLE thread[2] = {}, wake = 0, seek = 0; volatile bool stop = false, can = true, hidden = false; bool hasTarget = false;
  int least() const { int k = 1; while (wide(k) < 380 * s) k++; return k; }
  int best(const RECT& a) const { int k = 1; while (tall(k + 1) <= (a.bottom - a.top) * 96 / 100 && wide(k + 1) <= a.right - a.left) k++; return k; }
  RECT monitor(bool work) const { MONITORINFO m{}; m.cbSize = sizeof m; GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &m); return work ? m.rcWork : m.rcMonitor; }
  void cloak(bool on) { BOOL b = on; DwmSetWindowAttribute(h, 13, &b, sizeof b); }

  // ---- dessin
  void blit(Canvas& c, const uint32_t* a, int aw, int ah, int stride, float x, float y, float k, float dim = 0) {
    int x0 = (int)std::lround(x), y0 = (int)std::lround(y), W = (int)std::lround(aw * k), H = (int)std::lround(ah * k); if (W < 1 || H < 1) return; std::vector<int> col(W); for (int i = 0; i < W; i++) col[i] = std::min(aw - 1, (int)((i + .5f) * aw / W));
    for (int j = 0; j < H; j++) { int Y = y0 + j; if (Y < 0 || Y >= c.h) continue; const uint32_t* p = a + (size_t)std::min(ah - 1, (int)((j + .5f) * ah / H)) * stride; uint32_t* o = c.p + (size_t)Y * c.w;
      for (int i = std::max(0, -x0); i < W && x0 + i < c.w; i++) { uint32_t v = p[col[i]]; if (!(v & 0xFFFFFF)) continue; uint32_t t = v >> 24; o[x0 + i] = t ? Canvas::over(o[x0 + i], v & 0xFFFFFF, 1 - t / 255.f) : 0xFF000000 | v; } }
  }
  // Petite ombre douce sous le plateau, de jour seulement.
  void shadow(Canvas& c, const uint32_t* a, int x, int y, int k) {
    if (day < .05f) return; int m = 2 * k, W = 224 * k + 2 * m, H = 288 * k + 2 * m, r = std::max(1, k * 2 / 3); mask.assign((size_t)W * H, 0); mask2.resize(mask.size());
    for (int j = 0; j < 288; j++) for (int i = 0; i < 224; i++) if (uint32_t v = a[j * 224 + i]; v & 0xFFFFFF) for (int q = 0; q < k; q++) memset(&mask[(size_t)(m + j * k + q) * W + m + i * k], 255 - (v >> 24), k);
    auto pass = [&](const std::vector<uint8_t>& s, std::vector<uint8_t>& d, int st, int n, int o, int lines) { for (int l = 0; l < lines; l++) { int sum = 0; const uint8_t* p = &s[(size_t)l * o]; uint8_t* q = &d[(size_t)l * o]; for (int i = 0; i <= r; i++) sum += p[(size_t)i * st]; for (int i = 0; i < n; i++) { q[(size_t)i * st] = (uint8_t)(sum / (2 * r + 1)); if (i + r + 1 < n) sum += p[(size_t)(i + r + 1) * st]; if (i - r >= 0) sum -= p[(size_t)(i - r) * st]; } } };
    pass(mask, mask2, 1, W, W, H); pass(mask2, mask, W, H, 1, W); int dy = std::max(1, (int)std::lround(k * .9f));
    for (int j = 0; j < H; j++) { int Y = y - m + dy + j; if (Y < 0 || Y >= c.h) continue; for (int i = 0; i < W; i++) if (uint8_t v = mask[(size_t)j * W + i]) { int X = x - m + i; if (X >= 0 && X < c.w) { uint32_t& o = c.p[(size_t)Y * c.w + X]; o = Canvas::over(o, 0x1A1838, v / 255.f * .30f * day); } } }
  }
  void words(Canvas& c, const Picture& p, int x, int y, int k) { if (p.strip) { int q = std::max(std::min(2, k), k - 1); blit(c, p.strip, p.stripW, 8, 224, (float)(x + px(26)), y + 32 * s - 4 * q, (float)q); } }
  void compose(const Picture& p) {
    if (!IsIconic(h)) GetWindowRect(h, &home); last = p; Canvas& c = main.c; size_t n = (size_t)w * ht; bool ok = false; EnterCriticalSection(&lock); if (front.size() == n && fw == w) { memcpy(c.p, front.data(), n * 4); ok = true; } LeaveCriticalSection(&lock);
    if (!ok) { if (plainFor != veil || plainDay != day) { plain.veil = plainFor = veil; plain.day = plainDay = day; plain.plain(); } memcpy(c.p, plain.out.data(), n * 4); }
    int k, x, y; area(k, x, y); if (p.fx) p.fx->light(c, k, x, y, s, day); shadow(c, p.game, x, y, k); blit(c, p.game, 224, 288, 224, (float)x, (float)y, (float)k); words(c, p, 0, 0, k); ui.gk = k; ui.gx = x; ui.gy = y; ui.draw(c, 0, 0, w, ht, corner()); if (p.ask) blit(c, p.ask, 224, 288, 224, (float)x, (float)y, (float)k);
  }

  // ---- animations : une fenetre de passage dessine le mouvement, la vraie est masquee pendant ce temps
  bool photograph(const RECT& r) {  // le bureau sans le jeu
    int W = r.right - r.left, H = r.bottom - r.top; photo.clear(); if (!can || !hide(true)) return false;
    Surface m; m.size(W, H); if (!m.c.p) return false; bool ok = copy(m.dc, r); GdiFlush(); if (ok) photo.assign(m.c.p, m.c.p + (size_t)W * H); m.free(); return ok;
  }
  void curtain(const RECT& r) { zone = r; if (veilWindow) DestroyWindow(veilWindow); veilWindow = make(inst, L"PacManAnimation", L"", WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TRANSPARENT, WS_POPUP, r); if (hidden) SetWindowDisplayAffinity(veilWindow, WDA_EXCLUDEFROMCAPTURE); over.size(r.right - r.left, r.bottom - r.top); fresh = true; }
  void stretch(RECT r, bool fullAfter, float time) {
    if (busy()) return; GetWindowRect(h, &from); to = r; RECT u; UnionRect(&u, &from, &to); bigOk = photograph(u); int W = u.right - u.left, H = u.bottom - u.top;
    if (bigOk) { big.source(photo.data(), W, H, s, Glass::fogOf(blur), Glass::cleanOf(blur)); int a = to.right - to.left, b = to.bottom - to.top; std::vector<uint32_t> f((size_t)a * b); for (int y = 0; y < b; y++) memcpy(&f[(size_t)y * a], &photo[(size_t)(y + to.top - u.top) * W + (to.left - u.left)], a * 4); EnterCriticalSection(&lock); feed.swap(f); feedAt = to; feedOk = true; LeaveCriticalSection(&lock); }
    big.veil = veil; big.day = day; if (bigOk) big.dress(); curtain(u); anim = STRETCH; at = 0; span = time; oldRadius = corner(); full = fullAfter;
  }
  float oldRadius = 0;
  void suck(bool in) {
    RECT r = from = home; RECT m = monitor(false), t = target; POINT c{(t.left + t.right) / 2, (t.top + t.bottom) / 2};
    if (!hasTarget || !PtInRect(&m, c)) { RECT wk = monitor(true); bool top = wk.top > m.top; t = {(m.left + m.right) / 2 - px(22), top ? m.top + px(4) : m.bottom - px(44), (m.left + m.right) / 2 + px(22), top ? m.top + px(44) : m.bottom - px(4)}; }
    to = t; RECT u; UnionRect(&u, &r, &t); curtain(u); anim = in ? IN_ : OUT_; at = 0; span = in ? .40f : .46f; if (in) { cloak(true); ShowWindow(h, SW_RESTORE); }
  }
  void animate(const Picture& p, float dt) {
    if (!fresh) at += dt / span; float t = clamp01(at); last = p; Canvas& c = over.c; if (!c.p) { finish(); return; }
    if (anim == STRETCH) {
      float e = easeInOut(t); auto mid = [&](int a, int b) { return a + (b - a) * e; }; float l = mid(from.left, to.left) - zone.left, tp = mid(from.top, to.top) - zone.top, r = mid(from.right, to.right) - zone.left, b = mid(from.bottom, to.bottom) - zone.top, rad = oldRadius + (corner() - oldRadius) * e;
      int x0 = (int)std::lround(l), y0 = (int)std::lround(tp), W = (int)std::lround(r) - x0, H = (int)std::lround(b) - y0; std::fill(c.p, c.p + (size_t)c.w * c.h, 0u); if (!bigOk) { plain.veil = veil; plain.day = day; plain.plain(); plainFor = veil; plainDay = day; } uint32_t flat = bigOk ? 0 : plain.out[(size_t)ht / 2 * w + w / 2];
      for (int y = std::max(0, y0); y < std::min(c.h, y0 + H); y++) {
        uint32_t* o = c.p + (size_t)y * c.w; int a = std::max(0, x0), n = std::min(c.w, x0 + W) - a; if (n < 1) continue; if (bigOk) big.row(a, y, n, o + a); else std::fill(o + a, o + a + n, flat);
        int v = std::min(y - y0, y0 + H - 1 - y), edge = (int)std::ceil(5 * s), reach = v < rad + edge ? (int)rad + edge : edge; if (rad < 1) continue;
        for (int i = 0; i < W; i++) { if (i == reach && v >= edge && W > 2 * reach) i = W - reach; int X = x0 + i; if (X < 0 || X >= c.w) continue; float nx, ny, d = Glass::edge(i + .5f, y - y0 + .5f, (float)W, (float)H, rad, nx, ny); int g = Glass::glow(d, nx, ny, 0, s); if (g) o[X] = Canvas::over(o[X], 0xFFFFFF, std::min(1.f, g / 230.f)); if (d < .5f) o[X] = Glass::mul(o[X], (int)(255 * clamp01(d + .5f))); }
      }
      int k0, k1, bx0, by0, bx1, by1; area(from.right - from.left, from.bottom - from.top, k0, bx0, by0); area(to.right - to.left, to.bottom - to.top, k1, bx1, by1); float k = k0 + (k1 - k0) * e; blit(c, p.game, 224, 288, 224, x0 + mid(bx0, bx1), y0 + mid(by0, by1), k);
      ui.draw(c, x0, y0, W, H, rad);
    } else { float q = anim == OUT_ ? t : 1 - t; genie(c, main.c.p, w, ht, from.left - zone.left, from.top - zone.top, (to.left + to.right) / 2.f - zone.left, (to.top + to.bottom) / 2.f - zone.top, (to.right - to.left) * .7f, q); }
    if (fresh) { ShowWindow(veilWindow, SW_SHOWNOACTIVATE); over.show(veilWindow); DwmFlush(); cloak(true); fresh = false; if (anim == STRETCH) { SetWindowPos(h, 0, to.left, to.top, to.right - to.left, to.bottom - to.top, SWP_NOZORDER | SWP_NOACTIVATE); sized(); } return; }
    over.show(veilWindow);
    if (at < 1) return; bool wait = false; if (anim == STRETCH && bigOk && at < 1.8f) { EnterCriticalSection(&lock); wait = feedOk || front.size() != (size_t)w * ht || fw != w; LeaveCriticalSection(&lock); } if (!wait) finish();
  }
  void finish() {
    int was = anim; anim = STILL; if (was == OUT_) ShowWindow(h, SW_MINIMIZE); else { compose(last); main.show(h); } cloak(false); DwmFlush(); if (veilWindow) { DestroyWindow(veilWindow); veilWindow = 0; } over.free(); photo.clear(); photo.shrink_to_fit(); SetEvent(wake); if (was == IN_) button();
  }

  // ---- fond : un fil a part photographie ce qu'il y a derriere la fenetre, qui est absente de sa propre photo
  bool hide(bool on) {
    EnterCriticalSection(&lock); bool ok = true;
#ifndef TEST
    if (on != hidden) { ok = SetWindowDisplayAffinity(h, on ? WDA_EXCLUDEFROMCAPTURE : 0); if (ok && on) { DwmFlush(); DwmFlush(); } }
#endif
    if (ok) hidden = on; LeaveCriticalSection(&lock); return ok;
  }
  bool copy(HDC to, const RECT& r) {
#ifdef TEST
    static HDC fdc = 0; if (!fdc) { fdc = CreateCompatibleDC(0); HBITMAP f = (HBITMAP)LoadImageW(0, L"fond.bmp", IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION); if (!f) return false; SelectObject(fdc, f); }
    return BitBlt(to, 0, 0, r.right - r.left, r.bottom - r.top, fdc, r.left, r.top, SRCCOPY);
#else
    HDC d = GetDC(0); BOOL ok = BitBlt(to, 0, 0, r.right - r.left, r.bottom - r.top, d, r.left, r.top, SRCCOPY); ReleaseDC(0, d); return ok;
#endif
  }
  void watch() {
    Glass g; Surface m; RECT seenAt{}; std::vector<uint32_t> seen, given; float v0 = -1, d0 = -1, r0 = -1, b0 = -1;
    while (!stop) {
      WaitForSingleObject(wake, 30); if (stop) break; bool fed = false; RECT r; EnterCriticalSection(&lock); float v = veil, d = day, b = blur; if (feedOk) { given.swap(feed); r = feedAt; fed = true; } LeaveCriticalSection(&lock);
      bool changed = v != v0 || d != d0 || b != b0; float rad;
      if (fed) { seen.swap(given); rad = corner(); }
      else {
        if (busy() || !can || IsIconic(h) || !IsWindowVisible(h) || !GetWindowRect(h, &r)) continue; int W = r.right - r.left, H = r.bottom - r.top; if (W < 8 || H < 8) continue; rad = corner();
        bool moved = !EqualRect(&r, &seenAt); if (live || moved) {
          if (!hide(true)) { can = false; continue; } // Windows trop ancien : on garde le voile transparent
          m.size(W, H); if (!m.c.p || !copy(m.dc, r)) continue; GdiFlush(); if (busy()) continue; size_t n = (size_t)W * H; if (seen.size() == n && !memcmp(seen.data(), m.c.p, n * 4)) { seenAt = r; if (!changed) continue; } else { seen.assign(m.c.p, m.c.p + n); fed = true; }
        } else { hide(false); if (!changed) continue; }
      }
      int W = r.right - r.left, H = r.bottom - r.top; seenAt = r; if (seen.size() != (size_t)W * H) continue; g.prepare(W, H, s, rad); if (fed || !g.sourced(W, H) || r0 != rad || b != b0) { g.source(seen.data(), W, H, s, Glass::fogOf(b), Glass::cleanOf(b)); float mean = 0, busy = 0; g.study(mean, busy); behind = mean; busy_ = busy; b0 = b; } g.veil = v0 = v; g.day = d0 = d; r0 = rad; g.render();
      EnterCriticalSection(&lock); front.swap(g.out); fw = W; feedOk = false; LeaveCriticalSection(&lock); g.out.resize((size_t)W * H);
    }
    m.free();
  }
  // Place du bouton du jeu dans la barre des taches, pour viser juste.
  void findButton() {
    if (FAILED(CoInitializeEx(0, COINIT_MULTITHREADED))) return; IUIAutomation* a = 0; const GUID cls = {0xff48dba4, 0x60ef, 0x4201, {0xaa, 0x87, 0x54, 0x10, 0x3e, 0xef, 0x59, 0x4e}}, iid = {0x30cbe57d, 0xd9d0, 0x452a, {0xab, 0x13, 0x7a, 0xc5, 0xac, 0x48, 0x25, 0xee}};
    CoCreateInstance(cls, 0, CLSCTX_INPROC_SERVER, iid, (void**)&a);
    while (!stop && a) {
      WaitForSingleObject(seek, INFINITE); if (stop) break; Sleep(700); HWND bar = FindWindowW(L"Shell_TrayWnd", 0); IUIAutomationElement* e = 0; if (!bar || FAILED(a->ElementFromHandle(bar, &e)) || !e) continue;
      VARIANT v; v.vt = VT_I4; v.lVal = 50000; IUIAutomationCondition* c = 0; IUIAutomationElementArray* l = 0; a->CreatePropertyCondition(30003, v, &c); int n = 0; if (c && SUCCEEDED(e->FindAll(TreeScope_Descendants, c, &l)) && l) l->get_Length(&n);
      for (int i = 0; i < n; i++) { IUIAutomationElement* b = 0; if (FAILED(l->GetElement(i, &b)) || !b) continue; BSTR t = 0; RECT q{}; if (SUCCEEDED(b->get_CurrentName(&t)) && t && !wcsncmp(t, L"ReBorneArcade", 13) && SUCCEEDED(b->get_CurrentBoundingRectangle(&q)) && q.right > q.left) { target = q; hasTarget = true; } if (t) SysFreeString(t); b->Release(); }
      if (l) l->Release(); if (c) c->Release(); e->Release();
    }
    if (a) a->Release(); CoUninitialize();
  }
};
static View V;

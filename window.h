// Fenetre sans cadre, en verre : fond pris derriere elle, animations (plein ecran, taille, aspiration vers la barre des taches), deplacement.
#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <uiautomationclient.h>
#include "glass.h"
#include "panel.h"
#include "perf.h"
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x11
#endif

// Une image que Windows affiche avec la transparence de chaque point.
struct Surface {
  HDC dc = 0; HBITMAP bmp = 0; Canvas c;
  void size(int w, int h) { if (c.w == w && c.h == h && dc) return; free(); BITMAPINFO b{}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0}; dc = CreateCompatibleDC(0); bmp = CreateDIBSection(0, &b, DIB_RGB_COLORS, (void**)&c.p, 0, 0); if (bmp) SelectObject(dc, bmp); c.w = w; c.h = h; }
  void free() { if (dc) DeleteDC(dc); if (bmp) DeleteObject(bmp); dc = 0; bmp = 0; c = Canvas(); }
  void show(HWND h) { HDC d = GetDC(h); BitBlt(d, 0, 0, c.w, c.h, dc, 0, 0, SRCCOPY); ReleaseDC(h, d); GdiFlush(); }
  void show(HWND h, const std::vector<RECT>& part) { HDC d = GetDC(h); for (auto& r : part) BitBlt(d, r.left, r.top, r.right - r.left, r.bottom - r.top, dc, r.left, r.top, SRCCOPY); ReleaseDC(h, d); GdiFlush(); }
};
#include "neon.h"
#include "trail.h"
// Temps restant de la super-pastille, sous le plateau : part de 0 a 1.
struct Gauge { float part = 0; bool show = false; bool operator==(const Gauge& o) const { return part == o.part && show == o.show; } };
struct Picture { Gauge gauge; const uint32_t *game = nullptr, *strip = nullptr; int stripW = 0; const uint32_t* ask = nullptr; Neon* fx = nullptr; struct Aura { float x = 0, y = 0; uint32_t rgb = 0; float power = 0; bool operator==(const Aura& o) const { return x == o.x && y == o.y && rgb == o.rgb && power == o.power; } } aura[2]; int auras = 0; const Trail* trails = nullptr; };   // trails : TRAILS rubans, ou rien   // game : 224x288, noir = transparent, octet haut = transparence ; strip : texte de 8 points de haut

struct View {
  HWND h = 0; float s = 1, day = 0, veil = .5f, blur = .5f; volatile float behind = 0, busy_ = 0; int w = 0, ht = 0; bool solid = false, live = true, shy = true, still = false, full = false, check = false; int checked = 0, wrong = 0; // solid : mode performance, un fond opaque, sans photo du bureau, sans flou ni ombre ; live : le verre suit ce qui bouge derriere ; shy : absent des captures ; still : pas d'animation de fenetre
  Interface ui;
  int bar() const { return px(60); } int pad() const { return px(18); } int foot() const { return px(30); } /* sous le jeu, avec la place de la jauge */ int px(float v) const { return (int)std::lround(v * s); }
  bool ready() const { return h && main.c.p; } bool busy() const { return anim != STILL; } float corner() const { return full ? 0 : 22 * s; }
  void area(int W, int H, int& k, int& x, int& y) const { k = std::max(1, std::min((W - 2 * pad()) / 224, (H - bar() - foot()) / 288)); x = (W - 224 * k) / 2; y = bar() + std::max(0, (H - bar() - foot() - 288 * k) / 2); }
  void area(int& k, int& x, int& y) const { area(w, ht, k, x, y); }
  int wide(int k) const { return 224 * k + 2 * pad(); } int tall(int k) const { return 288 * k + bar() + foot(); }

  static HWND make(HINSTANCE i, const wchar_t* cls, const wchar_t* title, DWORD ex, DWORD style, RECT r) {
    HWND h = CreateWindowExW(ex, cls, title, style, r.left, r.top, r.right - r.left, r.bottom - r.top, 0, 0, i, 0);
    // Une zone de flou vide : Windows respecte alors la transparence de chaque point, sans rien flouter lui-meme.
    DWM_BLURBEHIND b{}; b.dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION; b.fEnable = TRUE; b.hRgnBlur = CreateRectRgn(0, 0, -1, -1); DwmEnableBlurBehindWindow(h, &b); DeleteObject(b.hRgnBlur);
    DWORD corner = 1, none = 0xFFFFFFFE; BOOL yes = TRUE; DwmSetWindowAttribute(h, 33, &corner, 4); DwmSetWindowAttribute(h, 34, &none, 4); DwmSetWindowAttribute(h, 3, &yes, 4); // coins, bord et animations sont les notres
    return h;
  }
  HWND create(HINSTANCE i, const wchar_t* cls, const wchar_t* title) {
    inst = i; HDC d = GetDC(0); s = std::max(1.f, GetDeviceCaps(d, LOGPIXELSX) / 96.f); ReleaseDC(0, d); ui.s = s; InitializeCriticalSection(&lock); InitializeCriticalSection(&shot);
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
    SetWindowRgn(h, full ? 0 : shapeRgn(w, ht, corner()), FALSE); main.size(w, ht); drawn = false; plain.prepare(w, ht, s, corner()); plainFor = -1;
  }
  void look(float opacity, float dayness, float fog) { if (opacity == veil && dayness == day && fog == blur) return; EnterCriticalSection(&lock); veil = opacity; day = dayness; blur = fog; LeaveCriticalSection(&lock); ui.day = day; SetEvent(wake); }

  void paint(const Picture& p, float dt) {
    if (!main.c.p) return; if (anim != STILL) { animate(p, dt); if (anim != STILL) return; } if (IsIconic(h)) return;
    // On ne redessine que ce qui change : rien, quelques cases du jeu, ou tout.
    int k, x, y; area(k, x, y); uint64_t light = p.fx ? p.fx->key() : 0, look = ui.key(); auto mix = [&](uint64_t v) { look = (look ^ v) * 1099511628211ull; }; mix((uint64_t)(day * 1000)); mix(ui.set.quick); if (p.strip) for (int j = 0; j < 8; j++) for (int i = 0; i < p.stripW; i++) mix(p.strip[j * 224 + i]); if (p.ask) for (int i = 0; i < 224 * 288; i++) if (p.ask[i]) mix(p.ask[i] + (uint64_t)i * 4294967296ull);
    dirty.clear(); int tiles = 0; bool same = drawn && look == looked && w == bw && ht == bh; since += dt; const bool lately = light != lit || serial != based; if (lately && since >= .0155f) same = false; // le verre et la lumiere, les plus lourds, se refont 60 fois par seconde au plus
    if (same) { tiles = changes(p.game, k, x, y); tiles += moved(p, k, x, y); if (!(p.gauge == gauged)) { dirty.push_back(tube(k, x, y)); tiles++; } }
    for (auto& r : dirty) if (r.top < px(62) && r.right > w - px(175)) tiles = 9999; // sous la barre de boutons : tout redessiner
    if (same && !tiles) return; last = p; const bool open = ui.open.v > 0 || p.ask || ui.ask.v > 0;
    if (same && open) { idle += dt; if (idle < .045f) return; } idle = 0; // sous l'onglet ouvert, l'image du jeu suffit a 20 par seconde
    if (!same || open || tiles > 400) { { Perf::Span q(P_, Perf::COMPOSE); compose(p); } lit = light; looked = look; since = 0; Perf::Span q(P_, Perf::SHOW); main.show(h); }
    else { { Perf::Span q(P_, Perf::PART); for (auto& r : dirty) patch(p, r, k, x, y); } Perf::Span q(P_, Perf::SHOW); main.show(h, dirty); }
    std::copy(p.game, p.game + 224 * 288, shown); std::copy(p.aura, p.aura + 2, lit_); lits = p.auras; gauged = p.gauge; for (int i = 0; i < TRAILS; i++) left[i] = p.trails ? p.trails[i] : Trail();
    if (check) { uint64_t l = lit, o = looked; std::vector<uint32_t> a(main.c.p, main.c.p + (size_t)w * ht); LONG had = based; if (serial == had && !lately) { compose(p); if (based == had) { checked++; if (memcmp(a.data(), main.c.p, a.size() * 4)) wrong++; } } lit = l; looked = o; } // essai : le dessin par morceaux doit donner exactement l'image complete
  }
  LRESULT hit(int sx, int sy) const { POINT p{sx, sy}; ScreenToClient(h, &p); int k, x, y; area(k, x, y); if (full || ui.asking() || ui.at(p.x, p.y) || pulled(p.x, p.y)) return HTCLIENT; return p.x >= x && p.y >= y && p.x < x + 224 * k && p.y < y + 288 * k ? HTCLIENT : HTCAPTION; }
  const wchar_t* cursor(bool hand) const { POINT p; GetCursorPos(&p); ScreenToClient(h, &p); if (hand && !pull) return IDC_HAND; int c = pull ? pull : pulled(p.x, p.y); return !c ? IDC_ARROW : c == 1 || c == 4 ? IDC_SIZENWSE : IDC_SIZENESW; }
  // Coins : la taille passe d'un agrandissement entier a l'autre, pour garder des points nets.
  int pulled(int x, int y) const { if (full || ui.asking() || ui.at(x, y)) return 0; int e = px(26); bool l = x < e, r = x >= w - e, t = y < e, b = y >= ht - e; return l && t ? 1 : r && t ? 2 : l && b ? 3 : r && b ? 4 : 0; }
  bool grab(int x, int y) { pull = pulled(x, y); if (pull) SetCapture(h); return pull != 0; }
  void drop() { if (pull) { pull = 0; if (GetCapture() == h) ReleaseCapture(); } }
  bool drag() {
    if (!pull) return false; if (busy()) return true; POINT p; GetCursorPos(&p); RECT r; GetWindowRect(h, &r); bool l = pull & 1, t = pull < 3; int a = std::max<int>((l ? r.right - p.x : p.x - r.left) - 2 * pad() + 112, 0) / 224, b = std::max<int>((t ? r.bottom - p.y : p.y - r.top) - bar() - foot() + 144, 0) / 288;
    int k = std::min(best(monitor(true)), std::max(least(), std::max(a, b))), c, i, j; area(c, i, j); if (k != c) { int W = wide(k), H = tall(k); RECT q{l ? r.right - W : r.left, t ? r.bottom - H : r.top, 0, 0}; q.right = q.left + W; q.bottom = q.top + H; if (still) jump(q, false); else stretch(q, false, .22f); }
    return true;
  }
  void fullscreen() { if (busy()) return; if (still) { RECT r; GetWindowRect(h, &r); if (!full) back = r; jump(full ? back : monitor(false), !full); return; } RECT r; GetWindowRect(h, &r); if (full) stretch(back, false, .42f); else { back = r; stretch(monitor(false), true, .42f); } }
  // Changement de taille sans animation : le nouveau verre est prepare avant, pour ne pas clignoter.
  void jump(const RECT& r, bool fullAfter) {
    int W = r.right - r.left, H = r.bottom - r.top; LONG was = serial; bool ok = !solid && photograph(r); full = fullAfter; if (ok) { EnterCriticalSection(&lock); feed.swap(photo); feedAt = r; feedOk = true; LeaveCriticalSection(&lock); SetEvent(wake); for (int i = 0; i < 60 && serial == was; i++) Sleep(5); }
    photo.clear(); SetWindowPos(h, 0, r.left, r.top, W, H, SWP_NOZORDER | SWP_NOACTIVATE); sized(); compose(last); main.show(h); SetEvent(wake);
  }
  // Reduire et rouvrir : vrai si l'animation s'en charge.
  bool minimize() { if (still && !busy()) return false; if (busy() || IsIconic(h) || !main.c.p) return busy(); compose(last); suck(false); return true; }
  bool restore() { drawn = false; if (still || !IsIconic(h) || busy() || !main.c.p) return false; suck(true); return true; }
  void lost() { drawn = false; } // Windows a pu oublier notre image : la prochaine sera redessinee en entier
  bool top(int y) const { return y >= 0 && y < bar(); }
  void button() { SetEvent(seek); }
  void again() { refresh = true; SetEvent(wake); } // reprendre une photo du bureau, quand le verre ne le suit pas

private:
  // Cases de 8 points du jeu qui ont change, regroupees en rectangles de la fenetre.
  std::vector<RECT> dirty; uint32_t shown[224 * 288] = {}; std::vector<uint32_t> base; uint64_t lit = 0, looked = 0; volatile LONG serial = 0; LONG based = -1; int bw = 0, bh = 0; bool drawn = false; float idle = 0, since = 0;
  int changes(const uint32_t* a, int k, int x, int y) {
    int n = 0, m = day < .05f ? 0 : 3 * k; std::vector<RECT> open, next; for (int r = 0; r < 36; r++) {
      bool on[29] = {}; for (int c = 0; c < 28; c++) for (int j = 0; j < 8 && !on[c]; j++) { size_t i = (size_t)(r * 8 + j) * 224 + c * 8; on[c] = memcmp(a + i, shown + i, 32) != 0; }
      next.clear(); for (int c = 0; c < 28; c++) if (on[c]) { int e = c; while (on[e]) e++; n += e - c; RECT q{x + c * 8 * k, y + r * 8 * k, x + e * 8 * k, y + (r + 1) * 8 * k}; for (auto& o : open) if (o.left == q.left && o.right == q.right) { q.top = o.top; o.right = o.left; break; } next.push_back(q); c = e; }
      for (auto& o : open) if (o.right > o.left) dirty.push_back(o); open.swap(next); }
    for (auto& o : open) dirty.push_back(o); for (auto& o : dirty) o = {std::max<LONG>(0, o.left - m), std::max<LONG>(std::min<LONG>(o.top, px(54)), o.top - m), std::min<LONG>(w, o.right + m), std::min<LONG>(ht, o.bottom + m)}; return n;
  }
  // Lueur des joueurs : un disque doux de RAY points de rayon, pose sur le verre juste avant le plateau. Seule sa place est redessinee quand il avance.
  static constexpr int RAY = 15, TRAILS = 6; Trail left[TRAILS]; std::vector<uint8_t> ribbon; Picture::Aura lit_[2] = {}; int lits = 0;
  RECT ring(const Picture::Aura& a, int k, int x, int y) const { int X = x + (int)std::lround(a.x * k), Y = y + (int)std::lround(a.y * k), R = RAY * k; return {std::max(0, X - R), std::max(0, Y - R), std::min(w, X + R), std::min(ht, Y + R)}; }
  int moved(const Picture& p, int k, int x, int y) {
    int n = 0; for (int i = 0; i < TRAILS; i++) { const Trail none, &t = p.trails ? p.trails[i] : none; if (t == left[i]) continue; RECT a = path(t, k, x, y), b = path(left[i], k, x, y), u; if (UnionRect(&u, &a, &b)) { dirty.push_back(u); n = 1; } }
    if (p.auras == lits && std::equal(p.aura, p.aura + p.auras, lit_)) return n;
    for (int i = 0; i < std::max(p.auras, lits); i++) { RECT a = i < lits ? ring(lit_[i], k, x, y) : ring(p.aura[i], k, x, y), b = i < p.auras ? ring(p.aura[i], k, x, y) : a, u; if (i < lits && i < p.auras && !IntersectRect(&u, &a, &b)) { dirty.push_back(a); dirty.push_back(b); } else { UnionRect(&u, &a, &b); dirty.push_back(u); } }
    return 1;
  }
  // Place d'une trainee, en points de la borne, puis en points de la fenetre.
  static bool box(const Trail& t, RECT& q) {
    if (!t.n) return false; q = {1 << 20, 1 << 20, -(1 << 20), -(1 << 20)}; auto grow = [&](int x, int y) { q.left = std::min<LONG>(q.left, x - Trail::EDGE); q.top = std::min<LONG>(q.top, y - Trail::EDGE); q.right = std::max<LONG>(q.right, x + Trail::EDGE); q.bottom = std::max<LONG>(q.bottom, y + Trail::EDGE); };
    for (int i = 0; i < t.n; i++) grow(t.spot[i].x, t.spot[i].y); return true;
  }
  RECT path(const Trail& t, int k, int x, int y) const { RECT q, all{0, 0, w, ht}, z; if (!box(t, q)) return {}; q = {x + q.left * k, y + q.top * k, x + q.right * k, y + q.bottom * k}; return IntersectRect(&z, &q, &all) ? z : RECT{}; }
  void trail(Canvas& c, const Trail& t, int k, int x, int y, const RECT& r) {
    RECT g; if (!box(t, g)) return; const int W = g.right - g.left, H = g.bottom - g.top; ribbon.assign((size_t)W * H, 0); t.paint(ribbon.data(), g.left, g.top, W, H);
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) if (int f = ribbon[(size_t)j * W + i]) {
      const int X = x + (g.left + i) * k, Y = y + (g.top + j) * k, X0 = std::max<int>(r.left, X), X1 = std::min<int>(r.right, X + k), Y0 = std::max<int>(r.top, Y), Y1 = std::min<int>(r.bottom, Y + k);
      for (int v = Y0; v < Y1; v++) for (int u = X0; u < X1; u++) { uint32_t& o = c.p[(size_t)v * c.w + u]; o = Canvas::over(o, t.rgb, f / 255.f); } }
  }
  void aura(Canvas& c, const Picture& p, int k, int x, int y, const RECT& r) {
    if (p.trails) for (int i = 0; i < TRAILS; i++) if (p.trails[i].n) trail(c, p.trails[i], k, x, y, r);
    for (int i = 0; i < p.auras; i++) { const auto& a = p.aura[i]; RECT q = ring(a, k, x, y), z; if (!IntersectRect(&z, &q, &r)) continue; const int X0 = x + (int)std::lround(a.x * k), Y0 = y + (int)std::lround(a.y * k);
      int fall[256]; for (int j = 0; j < 256; j++) { float d = std::sqrt(j / 256.f), e = 1 - d; fall[j] = (int)(256 * a.power * e * e * (1 + 2 * d)); } const float to = 256.f / ((float)RAY * k * RAY * k); const int R = a.rgb >> 16 & 255, G = a.rgb >> 8 & 255, B = a.rgb & 255;
      for (int Y = z.top; Y < z.bottom; Y++) { uint32_t* o = c.p + (size_t)Y * c.w; for (int X = z.left; X < z.right; X++) { int j = (int)(((X - X0) * (X - X0) + (Y - Y0) * (Y - Y0)) * to); if (j > 255) continue; int f = fall[j], g = 256 - f; uint32_t v = o[X]; o[X] = 0xFF000000 | ((v >> 16 & 255) * g + R * f) >> 8 << 16 | ((v >> 8 & 255) * g + G * f) >> 8 << 8 | ((v & 255) * g + B * f) >> 8; } } }
  }
  void patch(const Picture& p, const RECT& r, int k, int x, int y) {
    Canvas& c = main.c; for (int j = r.top; j < r.bottom; j++) memcpy(c.p + (size_t)j * w + r.left, &base[(size_t)j * w + r.left], (size_t)(r.right - r.left) * 4); aura(c, p, k, x, y, r); shadow(c, p.game, x, y, k, &r); board(c, p.game, x, y, k, r); gauge(c, p.gauge, k, x, y, r);
  }
  // La jauge : une barre blanche sur fond gris, dans la marge sous le jeu, faite des memes gros points que la borne. Elle se vide vers la gauche point par point : le bord s'effrite sur quelques colonnes.
  Gauge gauged; static constexpr int SPAN = 150, CRUMBLE = 6;    // en points du jeu
  int rows(int k) const { return std::max(2, std::min((int)std::lround(16 * s / k), (foot() - px(4)) / k - 2)); } // sans le bord gris
  RECT tube(int k, int x, int y) const { const int W = SPAN * k, H = (rows(k) + 2) * k, top = y + 288 * k + (foot() - H) / 2; return {x + 112 * k - W / 2, top, x + 112 * k + W / 2, top + H}; }
  void gauge(Canvas& c, const Gauge& g, int k, int x, int y, const RECT& r) const {
    if (!g.show) return; const RECT q = tube(k, x, y); RECT z; if (!IntersectRect(&z, &q, &r)) return; const int n = rows(k) + 2; const float edge = g.part * (SPAN - 2 + CRUMBLE); // un bord gris d'un point tout autour
    for (int Y = z.top; Y < z.bottom; Y++) for (int X = z.left; X < z.right; X++) {
      const int i = (X - q.left) / k, j = (Y - q.top) / k; if ((!i || i == SPAN - 1) && (!j || j == n - 1)) continue; // coins coupes d'un point
      const uint32_t mix = (uint32_t)(i * 73 + j * 151 + 17) * 2654435761u; c.p[(size_t)Y * c.w + X] = i + (mix >> 24) / 256.f * CRUMBLE < edge + 1 && i && j && i < SPAN - 1 && j < n - 1 ? 0xFFFFFFFF : day > .5f ? 0xFF8A8A96 : 0xFF50505A;
    }
  }
  // L'image du jeu, agrandie d'un nombre entier : chaque point allume devient un carre.
  void board(Canvas& c, const uint32_t* a, int x, int y, int k, const RECT& r) {
    const int i0 = std::max(0, ((int)r.left - x) / k), i1 = std::min(224, ((int)r.right - x + k - 1) / k), j0 = std::max(0, ((int)r.top - y) / k), j1 = std::min(288, ((int)r.bottom - y + k - 1) / k);
    for (int j = j0; j < j1; j++) for (int i = i0; i < i1; i++) {
      uint32_t v = a[j * 224 + i]; if (!(v & 0xFFFFFF)) continue; int X0 = std::max<int>(r.left, x + i * k), X1 = std::min<int>(r.right, x + i * k + k), Y0 = std::max<int>(r.top, y + j * k), Y1 = std::min<int>(r.bottom, y + j * k + k); uint32_t t = v >> 24;
      for (int Y = Y0; Y < Y1; Y++) { uint32_t* o = c.p + (size_t)Y * c.w; for (int X = X0; X < X1; X++) o[X] = t ? Canvas::over(o[X], v & 0xFFFFFF, 1 - t / 255.f) : 0xFF000000 | v; }
    }
  }
  enum { STILL, STRETCH, OUT_, IN_ }; int anim = STILL; float at = 0, span = 1; RECT from{}, to{}, zone{}, back{}, target{}, home{}; HINSTANCE inst = 0; HWND veilWindow = 0; Surface main, over; Glass plain, big; bool bigOk = false, shaped = false; float plainFor = -1, plainDay = -1; int pull = 0;
  Picture last{}; std::vector<uint32_t> photo, shade, line; std::vector<uint8_t> mask, mask2;
  // shot : une seule photo du bureau a la fois, de l'instant ou la fenetre se cache jusqu'a la fin de la copie. Sinon l'autre fil peut la rendre visible entre les deux, et le jeu se retrouve dans son propre fond.
  CRITICAL_SECTION shot; struct Shooting { CRITICAL_SECTION& c; Shooting(CRITICAL_SECTION& c) : c(c) { EnterCriticalSection(&c); } ~Shooting() { LeaveCriticalSection(&c); } };
  CRITICAL_SECTION lock; std::vector<uint32_t> front, feed; RECT feedAt{}; bool feedOk = false, fresh = false; int fw = 0; HANDLE thread[2] = {}, wake = 0, seek = 0; volatile bool refresh = false, stop = false, can = true, hidden = false; bool hasTarget = false, veilHidden = false;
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
  void shadow(Canvas& c, const uint32_t* a, int x, int y, int k, const RECT* only = nullptr) {
    if (solid || day < .05f) return; const int m = 2 * k, r = std::max(1, k * 2 / 3), dy = std::max(1, (int)std::lround(k * .9f));
    // Zone de l'ombre a dessiner, puis la meme avec la marge du flou.
    RECT z{x - m, y - m + dy, x + 224 * k + m, y + 288 * k + m + dy}; if (only) { z.left = std::max(z.left, only->left); z.top = std::max(z.top, only->top); z.right = std::min(z.right, only->right); z.bottom = std::min(z.bottom, only->bottom); } z.left = std::max<LONG>(z.left, 0); z.top = std::max<LONG>(z.top, 0); z.right = std::min<LONG>(z.right, c.w); z.bottom = std::min<LONG>(z.bottom, c.h); if (z.right <= z.left || z.bottom <= z.top) return;
    const int ox = z.left - r, oy = z.top - dy - r, W = z.right - z.left + 2 * r, H = z.bottom - z.top + 2 * r; mask.assign((size_t)W * H, 0); mask2.resize(mask.size());
    const int i0 = std::max(0, (ox - x) / k), i1 = std::min(224, (ox + W - x + k - 1) / k), j0 = std::max(0, (oy - y) / k), j1 = std::min(288, (oy + H - y + k - 1) / k);
    for (int j = j0; j < j1; j++) for (int i = i0; i < i1; i++) if (uint32_t v = a[j * 224 + i]; v & 0xFFFFFF) { int X0 = std::max(0, x + i * k - ox), X1 = std::min(W, x + i * k + k - ox); if (X1 > X0) for (int q = std::max(0, y + j * k - oy); q < std::min(H, y + j * k + k - oy); q++) memset(&mask[(size_t)q * W + X0], 255 - (v >> 24), X1 - X0); }
    auto pass = [&](const std::vector<uint8_t>& s, std::vector<uint8_t>& d, int st, int n, int o, int lines) { for (int l = 0; l < lines; l++) { int sum = 0; const uint8_t* p = &s[(size_t)l * o]; uint8_t* q = &d[(size_t)l * o]; for (int i = 0; i <= r && i < n; i++) sum += p[(size_t)i * st]; for (int i = 0; i < n; i++) { q[(size_t)i * st] = (uint8_t)(sum / (2 * r + 1)); if (i + r + 1 < n) sum += p[(size_t)(i + r + 1) * st]; if (i - r >= 0) sum -= p[(size_t)(i - r) * st]; } } };
    pass(mask, mask2, 1, W, W, H); pass(mask2, mask, W, H, 1, W);
    for (int Y = z.top; Y < z.bottom; Y++) { const uint8_t* q = &mask[(size_t)(Y - z.top + r) * W + r]; uint32_t* o = c.p + (size_t)Y * c.w; for (int X = z.left; X < z.right; X++) if (uint8_t v = q[X - z.left]) o[X] = Canvas::over(o[X], 0x1A1838, v / 255.f * .46f * day); }
  }
  void words(Canvas& c, const Picture& p, int x, int y, int k) { if (p.strip) { int q = std::max(std::min(2, k), k - 1); blit(c, p.strip, p.stripW, 8, 224, (float)(x + px(26)), y + 32 * s - 4 * q, (float)q); } }
  // Le verre et la lumiere, gardes d'une image a l'autre ; puis, par-dessus, l'ombre, le jeu et les boutons.
  void ground(const Picture& p, int k, int x, int y) {
    size_t n = (size_t)w * ht; base.resize(n); bool ok = false; EnterCriticalSection(&lock); based = serial; if (!solid && front.size() == n && fw == w) { memcpy(base.data(), front.data(), n * 4); ok = true; } LeaveCriticalSection(&lock); bw = w; bh = ht;
    if (!ok) { const float v = solid ? 1 : veil; if (plainFor != v || plainDay != day) { plain.veil = plainFor = v; plain.shade = solid; plain.day = plainDay = day; plain.plain(); } memcpy(base.data(), plain.out.data(), n * 4); }
    if (p.fx) { Perf::Span q(P_, Perf::NEON); Canvas b; b.p = base.data(); b.w = w; b.h = ht; p.fx->light(b, k, x, y); }
  }
  void compose(const Picture& p) {
    if (!IsIconic(h)) GetWindowRect(h, &home); last = p; Canvas& c = main.c; int k, x, y; area(k, x, y); uint64_t now = p.fx ? p.fx->key() : 0; if (now != grounded || based != serial || bw != w || bh != ht || groundDay != day || groundSolid != solid || (now >> 63)) { ground(p, k, x, y); grounded = now; groundDay = day; groundSolid = solid; }
    memcpy(c.p, base.data(), base.size() * 4); aura(c, p, k, x, y, {0, 0, w, ht}); shadow(c, p.game, x, y, k); board(c, p.game, x, y, k, {0, 0, w, ht}); gauge(c, p.gauge, k, x, y, {0, 0, w, ht}); words(c, p, 0, 0, k); ui.gk = k; ui.gx = x; ui.gy = y; { Perf::Span q(P_, Perf::UI_); ui.draw(c, 0, 0, w, ht, corner()); } if (p.ask) blit(c, p.ask, 224, 288, 224, (float)x, (float)y, (float)k); drawn = true; lit = looked = 0;
  }
  uint64_t grounded = 0; float groundDay = -1; bool groundSolid = false;

  // ---- animations : une fenetre de passage dessine le mouvement, la vraie est masquee pendant ce temps
  bool photograph(const RECT& r) {  // le bureau sans le jeu
    int W = r.right - r.left, H = r.bottom - r.top; photo.clear(); Surface m; Shooting one(shot); if (!can || !hide(true)) return false;
    m.size(W, H); if (!m.c.p) return false; bool ok = copy(m.dc, r); GdiFlush(); if (ok) photo.assign(m.c.p, m.c.p + (size_t)W * H); m.free(); return ok;
  }
  void curtain(const RECT& r) { zone = r; if (veilWindow) DestroyWindow(veilWindow); veilWindow = make(inst, L"PacManAnimation", L"", WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TRANSPARENT, WS_POPUP, r); veilHidden = hidden; if (veilHidden) SetWindowDisplayAffinity(veilWindow, WDA_EXCLUDEFROMCAPTURE); over.size(r.right - r.left, r.bottom - r.top); fresh = true; }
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
      const int y1 = std::max(0, y0); spread(std::min(c.h, y0 + H) - y1, 32, [&](int first, int end) { for (int y = y1 + first; y < y1 + end; y++) {
        uint32_t* o = c.p + (size_t)y * c.w; int a = std::max(0, x0), n = std::min(c.w, x0 + W) - a; if (n < 1) continue; if (bigOk) big.row(a, y, n, o + a); else std::fill(o + a, o + a + n, flat);
        int v = std::min(y - y0, y0 + H - 1 - y), edge = (int)std::ceil(5 * s), reach = v < rad + edge ? (int)rad + edge : edge; if (rad < 1) continue;
        for (int i = 0; i < W; i++) { if (i == reach && v >= edge && W > 2 * reach) i = W - reach; int X = x0 + i; if (X < 0 || X >= c.w) continue; float nx, ny, d = Glass::edge(i + .5f, y - y0 + .5f, (float)W, (float)H, rad, nx, ny); int g = Glass::glow(d, nx, ny, 0, s); if (g) o[X] = Canvas::over(o[X], 0xFFFFFF, std::min(1.f, g / 230.f)); if (d < .5f) o[X] = Glass::mul(o[X], (int)(255 * clamp01(d + .5f))); }
      } });
      int k0, k1, bx0, by0, bx1, by1; area(from.right - from.left, from.bottom - from.top, k0, bx0, by0); area(to.right - to.left, to.bottom - to.top, k1, bx1, by1); float k = k0 + (k1 - k0) * e; blit(c, p.game, 224, 288, 224, x0 + mid(bx0, bx1), y0 + mid(by0, by1), k);
      ui.draw(c, x0, y0, W, H, rad);
    } else { float q = anim == OUT_ ? t : 1 - t; genie(c, main.c.p, w, ht, from.left - zone.left, from.top - zone.top, (to.left + to.right) / 2.f - zone.left, (to.top + to.bottom) / 2.f - zone.top, (to.right - to.left) * .7f, q); }
    if (fresh) { ShowWindow(veilWindow, SW_SHOWNOACTIVATE); over.show(veilWindow); DwmFlush(); cloak(true); fresh = false; if (anim == STRETCH) { SetWindowPos(h, 0, to.left, to.top, to.right - to.left, to.bottom - to.top, SWP_NOZORDER | SWP_NOACTIVATE); sized(); } return; }
    over.show(veilWindow);
    if (at < 1) return; bool wait = false; if (anim == STRETCH && bigOk && at < 1.8f) { EnterCriticalSection(&lock); wait = feedOk || front.size() != (size_t)w * ht || fw != w; LeaveCriticalSection(&lock); } if (!wait) finish();
  }
  void finish() {
    Shooting none(shot); // pas de photo tant que la fenetre de passage est a l'ecran
    int was = anim; anim = STILL; if (was == OUT_) ShowWindow(h, SW_MINIMIZE); else { compose(last); main.show(h); } cloak(false); DwmFlush(); if (veilWindow) { DestroyWindow(veilWindow); veilWindow = 0; } over.free(); photo.clear(); photo.shrink_to_fit(); SetEvent(wake); if (was == IN_) button();
  }

  // ---- fond : un fil a part photographie ce qu'il y a derriere la fenetre, qui est absente de sa propre photo
  bool hide(bool on) {
    bool ok = true, wait = false; EnterCriticalSection(&lock);
#ifndef TEST
    if (on != hidden) { ok = SetWindowDisplayAffinity(h, on ? WDA_EXCLUDEFROMCAPTURE : 0); wait = ok && on; }
#else
    if (on && !hidden) wait = true;
#endif
    if (ok) hidden = on; LeaveCriticalSection(&lock); if (wait) { DwmFlush(); DwmFlush(); 
#ifdef TEST
      Sleep(33); // Wine n'attend pas l'ecran
#endif
    } return ok; // l'attente se fait sans bloquer le dessin
  }
  bool copy(HDC to, const RECT& r) {
#ifdef TEST
    // Essai PHOTO : combien de photos du bureau prises alors que le jeu y serait visible.
    if (getenv("PHOTO")) { static volatile LONG all = 0, bad = 0; InterlockedIncrement(&all); if (!hidden || (veilWindow && !veilHidden)) InterlockedIncrement(&bad); if (FILE* f = fopen("photo.txt", "w")) { fprintf(f, "%ld photos, %ld avec le jeu dedans\n", all, bad); fclose(f); } }
    static HDC fdc = 0; if (!fdc) { fdc = CreateCompatibleDC(0); HBITMAP f = (HBITMAP)LoadImageW(0, L"fond.bmp", IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION); if (!f) return false; SelectObject(fdc, f); }
    int slip = check && checked > 1500 && checked < 2300 ? GetTickCount() / 40 % 90 : 0; return BitBlt(to, 0, 0, r.right - r.left, r.bottom - r.top, fdc, r.left - slip, r.top, SRCCOPY);
#else
    HDC d = GetDC(0); BOOL ok = BitBlt(to, 0, 0, r.right - r.left, r.bottom - r.top, d, r.left, r.top, SRCCOPY); ReleaseDC(0, d); return ok;
#endif
  }
  void watch() {
    Glass g; Surface m; RECT seenAt{}; std::vector<uint32_t> seen, given; float v0 = -1, d0 = -1, r0 = -1, b0 = -1;
    // Photographier le bureau coute cher et peut retenir l'affichage de Windows : on espace les photos quand rien ne bouge derriere, et selon le temps qu'elles prennent.
    double next = 0, quiet = 0, moveAt = 0; RECT placed{};
    while (!stop) {
      const bool follow = live && !full; // en plein ecran, une photo coute trop cher pour etre refaite sans arret
      bool woken = WaitForSingleObject(wake, solid ? 250 : 30) == WAIT_OBJECT_0; if (stop) break; bool fed = false; RECT r; EnterCriticalSection(&lock); float v = veil, d = day, b = blur; if (feedOk) { given.swap(feed); r = feedAt; fed = true; } LeaveCriticalSection(&lock);
      if (solid) { if (hidden) { Shooting one(shot); hide(false); } v0 = -1; next = 0; continue; } // fond opaque : rien a photographier, donc rien a cacher aux captures
      bool changed = v != v0 || d != d0 || b != b0; float rad;
      if (fed) { seen.swap(given); rad = corner(); }
      else {
        if (busy() || !can || IsIconic(h) || !IsWindowVisible(h) || !GetWindowRect(h, &r)) continue; int W = r.right - r.left, H = r.bottom - r.top; if (W < 8 || H < 8) continue; rad = corner();
        double t = Perf::now(); if (!EqualRect(&r, &placed)) { placed = r; moveAt = t; } bool moved = !EqualRect(&r, &seenAt); if (!follow && moved && seen.size() && !woken && t - moveAt < 120 && W == seenAt.right - seenAt.left) continue; // sans suivi, on attend la fin du deplacement
        bool due = moved || (follow && t >= next) || (!follow && refresh); if (due) { Shooting one(shot); if (busy()) continue; refresh = false;
          if (!hide(true)) { can = false; continue; } // Windows trop ancien : on garde le voile transparent
          m.size(W, H); { Perf::Span q(P_, Perf::GRAB); if (!m.c.p || !copy(m.dc, r)) continue; GdiFlush(); } if (busy()) continue; double cost = Perf::now() - t; size_t n = (size_t)W * H; bool same = seen.size() == n && !memcmp(seen.data(), m.c.p, n * 4); if (!same) quiet = t; next = t + std::max(cost * 8, t - quiet > 500 ? 250. : 50.); if (same) { seenAt = r; if (!changed) continue; } else { seen.assign(m.c.p, m.c.p + n); fed = true; }
        if (!shy) hide(false); } else { if (hidden != shy) { Shooting one(shot); if (!busy()) hide(shy); } if (!changed) continue; }
      }
      int W = r.right - r.left, H = r.bottom - r.top; seenAt = r; if (seen.size() != (size_t)W * H) continue; g.prepare(W, H, s, rad); if (fed || !g.sourced(W, H) || r0 != rad || b != b0) { Perf::Span q(P_, Perf::BLUR); g.source(seen.data(), W, H, s, Glass::fogOf(b), Glass::cleanOf(b)); float mean = 0, busy = 0; g.study(mean, busy); behind = mean; busy_ = busy; b0 = b; } g.veil = v0 = v; g.day = d0 = d; r0 = rad; { Perf::Span q(P_, Perf::GLASS); g.render(); }
      EnterCriticalSection(&lock); front.swap(g.out); fw = W; feedOk = false; serial++; LeaveCriticalSection(&lock); g.out.resize((size_t)W * H);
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

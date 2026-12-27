// Mesure de fluidite : « ReBorneArcade.exe --mesure » joue tout seul une minute, puis ecrit mesure.txt a cote du programme.
// Rien n'est mesure en temps normal.
#pragma once
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include <windows.h>
#include <dxgi1_2.h>
#include <pdh.h>
#include <pdhmsg.h>

struct Perf {
  enum Part { GAME, COMPOSE, NEON, UI_, SHOW, WAIT, PART, GRAB, COMPARE, BLUR, GLASS, PARTS };
  bool on = false; double sum[PARTS] = {}, worst[PARTS] = {}; int times[PARTS] = {}; std::vector<float> frames;
  static double now() { static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart * 1000 / f.QuadPart; }
  void add(Part p, double ms) { if (!on) return; sum[p] += ms; worst[p] = std::max(worst[p], ms); times[p]++; }
  struct Span { Perf& p; Part k; double t; Span(Perf& a, Part b) : p(a), k(b), t(a.on ? now() : 0) {} ~Span() { if (p.on && t > 0) p.add(k, now() - t); } };

  // Part de la carte graphique prise par un programme (0 : tous), moteur le plus charge, comme dans le Gestionnaire des taches.
  PDH_HQUERY query = 0; PDH_HCOUNTER gpu = 0;
  void open() { if (PdhOpenQueryW(0, 0, &query)) { query = 0; return; } if (PdhAddEnglishCounterW(query, L"\\GPU Engine(*)\\Utilization Percentage", 0, &gpu)) gpu = 0; }
  void collect() { if (query && gpu) PdhCollectQueryData(query); }
  double load(DWORD pid) {
    if (!gpu) return -1; DWORD size = 0, n = 0; if (PdhGetFormattedCounterArrayW(gpu, PDH_FMT_DOUBLE, &size, &n, 0) != (PDH_STATUS)PDH_MORE_DATA) return -1; std::vector<uint8_t> b(size); auto* it = (PDH_FMT_COUNTERVALUE_ITEM_W*)b.data(); if (PdhGetFormattedCounterArrayW(gpu, PDH_FMT_DOUBLE, &size, &n, it)) return -1;
    std::vector<std::pair<std::wstring, double>> e; std::wstring me = L"pid_" + std::to_wstring(pid) + L"_"; for (DWORD i = 0; i < n; i++) { std::wstring s = it[i].szName; if (pid && s.find(me) == std::wstring::npos) continue; size_t p = s.find(L"_luid"); std::wstring k = p == std::wstring::npos ? s : s.substr(p); bool f = false; for (auto& q : e) if (q.first == k) { q.second += it[i].FmtValue.doubleValue; f = true; } if (!f) e.push_back({k, it[i].FmtValue.doubleValue}); }
    double m = 0; for (auto& q : e) m = std::max(m, q.second); return m;
  }
  static double cpu(HANDLE p) { FILETIME a, b, k, u; if (!p || !GetProcessTimes(p, &a, &b, &k, &u)) return 0; auto v = [](FILETIME f) { return (double)((uint64_t)f.dwHighDateTime << 32 | f.dwLowDateTime) / 1e4; }; return v(k) + v(u); }
  static DWORD pidOf(const wchar_t* cls) { HWND h = FindWindowW(cls, 0); DWORD p = 0; if (h) GetWindowThreadProcessId(h, &p); return p; }

  double t0 = 0, c0 = 0, last = 0;
  void begin() { std::fill(sum, sum + PARTS, 0.); std::fill(worst, worst + PARTS, 0.); std::fill(times, times + PARTS, 0); frames.clear(); collect(); t0 = last = now(); c0 = cpu(GetCurrentProcess()); on = true; }
  void frame() { if (!on) return; double t = now(); frames.push_back((float)(t - last)); last = t; }
  std::string end(const char* name) {
    on = false; double span = now() - t0, c = cpu(GetCurrentProcess()) - c0; collect(); SYSTEM_INFO si; GetSystemInfo(&si); std::vector<float> f = frames; std::sort(f.begin(), f.end()); size_t n = f.size(); if (!n) return ""; int slow = 0, freeze = 0; for (float v : f) { slow += v > 20.5f; freeze += v > 50; }
    double low = 0; size_t k = std::max<size_t>(1, n / 100); for (size_t i = n - k; i < n; i++) low += f[i]; char b[900]; int o = snprintf(b, sizeof b, "%-26s %6.1f im/s | 1%% les pires %5.1f im/s | pire image %5.1f ms | au-dela de 20 ms : %d sur %d | blocages (50 ms) %d | processeur %5.1f %% d'un coeur (%4.1f %% du total) | carte graphique : jeu %.1f %%, affichage de Windows %.1f %%, PC entier %.1f %%\r\n   ",
      name, n * 1000 / span, 1000 / (low / k), f[n - 1], slow, (int)n, freeze, c * 100 / span, c * 100 / span / si.dwNumberOfProcessors, load(GetCurrentProcessId()), load(pidOf(L"Dwm")), load(0));
    static const char* const N[PARTS] = {"jeu", "image", "neon", "boutons", "envoi", "attente", "cases", "photo", "compare", "flou", "verre"}; for (int i = 0; i < PARTS; i++) if (times[i]) o += snprintf(b + o, sizeof b - o, " %s %.2f/%.1f ms x%.0f/s", N[i], sum[i] / times[i], worst[i], times[i] * 1000 / span); return std::string(b) + "\r\n";
  }
  static std::string machine(HWND h, float scale) {
    wchar_t c[128] = {}; DWORD n = sizeof c; RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString", RRF_RT_REG_SZ, 0, c, &n); std::wstring s = L"Processeur : " + std::wstring(c) + L"\r\n";
    IDXGIFactory1* f = 0; const GUID id = {0x770aae78, 0xf26f, 0x4dba, {0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87}}; if (SUCCEEDED(CreateDXGIFactory1(id, (void**)&f)) && f) { IDXGIAdapter1* a = 0; for (UINT i = 0; SUCCEEDED(f->EnumAdapters1(i, &a)); i++) { DXGI_ADAPTER_DESC1 d; a->GetDesc1(&d); if (!(d.Flags & 2)) s += L"Carte graphique : " + std::wstring(d.Description) + L"\r\n"; a->Release(); } f->Release(); }
    MONITORINFOEXW m{}; m.cbSize = sizeof m; GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &m); DEVMODEW d{}; d.dmSize = sizeof d; EnumDisplaySettingsW(m.szDevice, ENUM_CURRENT_SETTINGS, &d); RECT r; GetClientRect(h, &r); SYSTEM_POWER_STATUS p{}; GetSystemPowerStatus(&p);
    s += L"Ecran : " + std::to_wstring(d.dmPelsWidth) + L" x " + std::to_wstring(d.dmPelsHeight) + L" a " + std::to_wstring(d.dmDisplayFrequency) + L" Hz, agrandissement " + std::to_wstring((int)(scale * 100)) + L" %\r\nFenetre du jeu : " + std::to_wstring(r.right) + L" x " + std::to_wstring(r.bottom) + L"\r\nAlimentation : " + (p.ACLineStatus == 1 ? L"secteur" : p.ACLineStatus == 0 ? L"batterie" : L"inconnue") + L"\r\n\r\n";
    std::string o(s.size() * 3 + 1, 0); o.resize(std::max(0, WideCharToMultiByte(CP_UTF8, 0, s.c_str(), (int)s.size(), &o[0], (int)o.size(), 0, 0))); return o;
  }
};
static Perf P_;

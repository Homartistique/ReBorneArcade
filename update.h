// Mises a jour : demande a GitHub la derniere version publiee, puis, si le joueur le veut, telecharge le programme et le remplace.
// Le fichier recu n'est installe que si son empreinte SHA-256 est celle annoncee par GitHub. Rien n'est envoye sur le joueur.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#include "version.h"

struct Update {
  enum State { IDLE, CHECKING, LATEST, FOUND, FAILED, LOADING, READY, BROKEN };
  static constexpr const char* REPO = "Homartistique/ReBorneArcade", * FILE_ = "ReBorneArcade.exe";
  std::atomic<int> state{IDLE}, percent{0};
  std::wstring exe;                                     // chemin du programme en cours
  std::string api = std::string("https://api.github.com/repos/") + REPO + "/releases/latest", home = std::string("https://github.com/") + REPO + "/releases/download/";
  std::string version, url, digest;                     // lus par la fenetre seulement une fois l'etat change

  bool busy() const { return state == CHECKING || state == LOADING; }
  void check() { if (busy() || state == READY) return; state = CHECKING; run([](Update& u) { u.state = u.look(); u.sweep(); }); }
  void load() { if (state != FOUND) return; percent = 0; state = LOADING; run([](Update& u) { u.state = u.fetch() ? READY : BROKEN; }); }
  // Lance la nouvelle version. L'appelant ferme ensuite celle-ci.
  bool restart() const {
    std::wstring line = L"\"" + exe + L"\"", dir = exe.substr(0, exe.find_last_of(L'\\') + 1); STARTUPINFOW s{}; s.cb = sizeof s; PROCESS_INFORMATION p{};
    if (!CreateProcessW(exe.c_str(), &line[0], 0, 0, FALSE, 0, 0, dir.c_str(), &s, &p)) return false; CloseHandle(p.hThread); CloseHandle(p.hProcess); return true;
  }

  // vrai si a est plus recente que b ; "v1.10.0" et "1.10.0" se valent ; "1.3.0-beta.2" vient avant "1.3.0"
  static bool newer(const std::string& a, const std::string& b) { int x[4], y[4]; if (!numbers(a, x) || !numbers(b, y)) return false; for (int i = 0; i < 4; i++) if (x[i] != y[i]) return x[i] > y[i]; return false; }
  static bool numbers(const std::string& s, int v[4]) {
    int n = 0, e = 0; const char* p = s.c_str(); if (*p == 'v') p++; if (s.size() >= 24 || sscanf(p, "%5d.%5d.%5d%n", v, v + 1, v + 2, &n) != 3) return false;
    v[3] = 1 << 30; if (p[n]) { if (sscanf(p + n, "-beta.%5d%n", v + 3, &e) != 1 || p[n + e]) return false; } return v[0] >= 0 && v[1] >= 0 && v[2] >= 0 && v[3] >= 0;
  }
  // Valeur du premier "cle": "..." a partir de from, vide si absente.
  static std::string value(const std::string& j, const std::string& key, size_t from, size_t* at = nullptr) {
    size_t p = j.find("\"" + key + "\"", from); if (p == std::string::npos) return ""; p += key.size() + 2; while (p < j.size() && (j[p] == ' ' || j[p] == ':')) p++; if (p >= j.size() || j[p] != '"') return "";
    size_t e = j.find('"', p + 1); if (e == std::string::npos) return ""; if (at) *at = e; return j.substr(p + 1, e - p - 1);
  }
  bool read(const std::string& j) {
    std::string tag = value(j, "tag_name", 0); int v[4]; if (!numbers(tag, v)) return false; version = tag[0] == 'v' ? tag.substr(1) : tag; url.clear(); digest.clear();
    size_t p = j.find("\"assets\""); while (p != std::string::npos) { size_t e = p; std::string n = value(j, "name", p, &e); if (e == p) break; if (n == FILE_) { digest = value(j, "digest", e); url = value(j, "browser_download_url", e); break; } p = e; }
    return true;
  }
  static std::string sha256(const std::vector<uint8_t>& b) {
    BCRYPT_ALG_HANDLE a = 0; BCRYPT_HASH_HANDLE h = 0; uint8_t d[32]; std::string s; if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, 0, 0)) return s;
    if (!BCryptCreateHash(a, &h, 0, 0, 0, 0, 0)) { if (!BCryptHashData(h, (PUCHAR)b.data(), (ULONG)b.size(), 0) && !BCryptFinishHash(h, d, 32, 0)) for (uint8_t c : d) { char t[3]; snprintf(t, 3, "%02x", c); s += t; } BCryptDestroyHash(h); }
    BCryptCloseAlgorithmProvider(a, 0); return s;
  }

private:
  using Task = void (*)(Update&); Task task = nullptr;
  void run(Task t) { task = t; HANDLE h = CreateThread(0, 0, [](void* p) -> DWORD { Update& u = *(Update*)p; u.task(u); return 0; }, this, 0, 0); if (h) CloseHandle(h); else state = FAILED; }
  // L'ancien programme se ferme pendant que le nouveau demarre : on insiste un peu avant de renoncer.
  void sweep() { std::wstring old = exe + L".old"; for (int i = 0; i < 60 && !DeleteFileW(old.c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND; i++) Sleep(100); DeleteFileW((exe + L".new").c_str()); }
  State look() {
    std::vector<uint8_t> b; int code = get(api, b, 4u << 20, false); if (code == 404) return LATEST; // aucune version publiee
    if (code != 200 || !read(std::string(b.begin(), b.end()))) return FAILED; return newer(version, VERSION) && url.compare(0, home.size(), home) == 0 && digest.compare(0, 7, "sha256:") == 0 ? FOUND : LATEST;
  }
  bool fetch() {
    std::vector<uint8_t> b; if (get(url, b, 64u << 20, true) != 200 || b.size() < 1024 || b[0] != 'M' || b[1] != 'Z' || "sha256:" + sha256(b) != digest) return false;
    std::wstring fresh = exe + L".new", old = exe + L".old"; HANDLE f = CreateFileW(fresh.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (f == INVALID_HANDLE_VALUE) return false;
    DWORD n = 0; bool ok = WriteFile(f, b.data(), (DWORD)b.size(), &n, 0) && n == b.size() && FlushFileBuffers(f); CloseHandle(f); if (!ok) { DeleteFileW(fresh.c_str()); return false; }
    // Un programme en cours ne peut pas etre ecrase, mais il peut etre renomme.
    if (!MoveFileExW(exe.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(fresh.c_str()); return false; }
    if (!MoveFileExW(fresh.c_str(), exe.c_str(), 0)) { MoveFileExW(old.c_str(), exe.c_str(), 0); DeleteFileW(fresh.c_str()); return false; } return true;
  }
  // Reponse HTTP, 0 si pas de reseau. Les redirections vers une adresse non chiffree sont refusees par WinHTTP.
  int get(const std::string& address, std::vector<uint8_t>& out, size_t most, bool count) {
    std::wstring u(address.begin(), address.end()); URL_COMPONENTS c{}; c.dwStructSize = sizeof c; wchar_t host[256] = {}; c.lpszHostName = host; c.dwHostNameLength = 255; c.dwUrlPathLength = (DWORD)-1; c.dwExtraInfoLength = (DWORD)-1;
    if (!WinHttpCrackUrl(u.c_str(), 0, 0, &c)) return 0;
#ifndef TEST
    if (c.nScheme != INTERNET_SCHEME_HTTPS) return 0;
#endif
    HINTERNET s = WinHttpOpen(L"ReBorneArcade", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, 0, 0, 0), h = 0, r = 0; int code = 0; DWORD v = 0, n = sizeof v, total = 0, got = 0; bool ok = false;
    if (s) { WinHttpSetTimeouts(s, 4000, 4000, 6000, 10000); h = WinHttpConnect(s, host, c.nPort, 0); } if (h) r = WinHttpOpenRequest(h, L"GET", c.lpszUrlPath, 0, 0, 0, c.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (r && WinHttpSendRequest(r, 0, 0, 0, 0, 0, 0) && WinHttpReceiveResponse(r, 0) && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &v, &n, 0)) {
      code = (int)v; n = sizeof total; if (!WinHttpQueryHeaders(r, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, 0, &total, &n, 0)) total = 0; uint8_t b[16384];
      while ((ok = WinHttpReadData(r, b, sizeof b, &got)) && got) { if (out.size() + got > most) { ok = false; break; } out.insert(out.end(), b, b + got); if (count && total) percent = (int)(out.size() * 100ull / total); }
      if (!ok || (total && out.size() != total)) code = 0;
    }
    if (r) WinHttpCloseHandle(r); if (h) WinHttpCloseHandle(h); if (s) WinHttpCloseHandle(s); return code;
  }
};

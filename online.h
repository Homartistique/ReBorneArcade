// Jeu en ligne direct entre deux PC (UDP), sans serveur de jeu. Chaque joueur donne un code a l'autre : il contient son
// adresse publique, trouvee avec STUN, et son adresse locale. Les deux PC s'ecrivent alors en meme temps, ce qui ouvre
// le passage dans leurs box. Rien n'est modifie dans la box ni dans le pare-feu.
// Sur le meme reseau local, pas besoin de code : le createur s'annonce et l'autre joueur le choisit dans une liste.
#pragma once
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdlib.h>
typedef int socklen_t_;
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <fcntl.h>
#include <unistd.h>
#include <thread>
#include <random>
typedef int SOCKET; typedef socklen_t socklen_t_;
#define INVALID_SOCKET (-1)
inline int closesocket(int k) { return ::close(k); }
#endif
#include <atomic>
#include <memory>
#include <string>
#include "session.h"

struct Addr { uint32_t ip = 0; uint16_t port = 0; bool ok() const { return ip && port; } bool operator==(const Addr& o) const { return ip == o.ip && port == o.port; } };

// Code : PAC9 + 31 caracteres (sans I, L, O, U, faciles a confondre). 17 octets utiles et 2 de controle.
struct Code {
  int kind = 0; uint32_t secret = 0; Addr pub, lan;           // kind : 0 invitation, 1 reponse
  static const char* alphabet() { return "0123456789ABCDEFGHJKMNPQRSTVWXYZ"; }
  static uint16_t crc(const uint8_t* p, int n) { uint16_t c = 0xFFFF; while (n--) { c ^= *p++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1; } return c; }
  std::string text() const {
    uint8_t b[20] = {}; b[0] = (uint8_t)(0x10 | kind); auto w = [&](int at, uint32_t v, int n) { for (int i = 0; i < n; i++) b[at + i] = (uint8_t)(v >> 8 * i); };
    w(1, secret, 4); w(5, pub.ip, 4); w(9, pub.port, 2); w(11, lan.ip, 4); w(15, lan.port, 2); w(17, crc(b, 17), 2);
    std::string s = "PAC9"; for (int i = 0; i < 31; i++) { if (i % 8 == 0) s += '-'; int bit = i * 5, v = (b[bit >> 3] << 8 | b[(bit >> 3) + 1]) >> (11 - (bit & 7)) & 31; s += alphabet()[v]; } return s;
  }
  // Retrouve un code dans un texte colle, meme entoure d'autres mots.
  static bool parse(const std::string& in, Code& c) {
    std::string t; for (char ch : in) { if (ch >= 'a' && ch <= 'z') ch -= 32; if ((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')) t += ch; if (t.size() > 20000) break; }
    for (size_t at = t.find("PAC9"); at != std::string::npos; at = t.find("PAC9", at + 1)) {
      if (at + 35 > t.size()) return false;
      uint8_t b[20] = {}; bool ok = true;
      for (int i = 0; i < 31 && ok; i++) { char ch = t[at + 4 + i]; if (ch == 'O') ch = '0'; if (ch == 'I' || ch == 'L') ch = '1'; const char* p = strchr(alphabet(), ch); if (!p) { ok = false; break; } int v = (int)(p - alphabet()), bit = i * 5; v <<= 11 - (bit & 7); b[bit >> 3] |= (uint8_t)(v >> 8); b[(bit >> 3) + 1] |= (uint8_t)v; }
      if (!ok || crc(b, 17) != (b[17] | b[18] << 8) || (b[0] & 0xFE) != 0x10) continue;
      auto r = [&](int o, int n) { uint32_t v = 0; for (int i = 0; i < n; i++) v |= (uint32_t)b[o + i] << 8 * i; return v; };
      c.kind = b[0] & 1; c.secret = r(1, 4); c.pub = {r(5, 4), (uint16_t)r(9, 2)}; c.lan = {r(11, 4), (uint16_t)r(15, 2)}; return true;
    }
    return false;
  }
};

struct Online {
  enum State { OFF, OPENING, WAIT_CODE, LINKING, PICK, MODE, PLAY, DONE, LOST };
  enum Type : uint8_t { HELLO = 1, INPUT = 2, READY = 3, BYE = 4, NAME = 5, KNOCK = 6, QUERY = 16, ANNOUNCE = 17 };
  struct Found { uint32_t id; Addr at; std::string user, machine; bool easy; int speed; double seen; };
  std::vector<Found> found;                                           // parties ouvertes sur le reseau local
  std::string user = "JOUEUR", machine = "PC", friendUser, friendMachine; bool local = false; // annonces seulement sur le reseau local
  static constexpr int LAN_PORT = 51980, LAN_PORTS = 4;               // plusieurs ports : deux jeux peuvent tourner sur le meme PC
  Game* g; State state = OFF; int me = 0; bool easy = false; int speed = 1; int col[2] = {6, 0}; Rules rules; bool go = false; // reglages de l'hote, couleur de chaque joueur
  std::string code, note, lost; std::unique_ptr<Session> s; int round = 0; bool ready = false, friendReady = false, strictNat = false;
  double now = 0, playSince = 0, stallSince = -1;
  const char* stunHost[2] = {"stun.l.google.com", "stun.cloudflare.com"}; const char* stunPort[2] = {"19302", "3478"};

  explicit Online(Game* game) : g(game) {}
  ~Online() { close(); }

  bool open(bool host) {
    close(); me = host ? 0 : 1; note.clear(); lost.clear(); code.clear(); strictNat = false; mine = Code{}; mine.kind = me; peer[0] = peer[1] = Addr{}; got = Addr{}; heard = false; seen = false; round = 0; pinged = false; echo = 0; loss = 0; jitter = .005; ready = friendReady = go = false; found.clear(); friendUser.clear(); friendMachine.clear(); local = false; target = 0; nextLan = 0;
    sock = socket(AF_INET, SOCK_DGRAM, 0); if (sock == INVALID_SOCKET) return false;
    sockaddr_in a{}; a.sin_family = AF_INET; if (bind(sock, (sockaddr*)&a, sizeof a)) { close(); return false; }
    setup(sock); openLan();
    if (host) mine.secret = random32();
    socklen_t_ n = sizeof a; getsockname(sock, (sockaddr*)&a, &n); mine.lan.port = ntohs(a.sin_port);
    look = std::make_shared<Lookup>(); for (int i = 0; i < 2; i++) { look->host[i] = stunHost[i]; look->port[i] = stunPort[i]; for (int k = 0; k < 12; k++) tid[i][k] = (uint8_t)random32(); mapped[i] = Addr{}; }
    startLookup(look); mine.lan.ip = localIp(); opened = now; nextStun = 0; state = OPENING; return true;
  }
  void close() { if (sock != INVALID_SOCKET) { if (state >= LINKING && state != LOST) for (int i = 0; i < 3; i++) packet(BYE, {}); closesocket(sock); } sock = INVALID_SOCKET; closeLan(); state = OFF; s.reset(); }

  // Code colle par le joueur. Renvoie faux avec une explication dans note.
  bool paste(const std::string& t) {
    Code c; if (state == OPENING) { note = "ATTENDS UN INSTANT"; return false; } if (state != WAIT_CODE && state != LINKING) return false;
    if (!Code::parse(t, c)) { note = t.find("PAC1-") != std::string::npos || t.find("PAC2-") != std::string::npos || t.find("PAC3-") != std::string::npos || t.find("PAC4-") != std::string::npos || t.find("PAC5-") != std::string::npos || t.find("PAC6-") != std::string::npos || t.find("PAC7-") != std::string::npos || t.find("PAC8-") != std::string::npos ? "CODE D'ANCIENNE VERSION" : "CE N'EST PAS UN CODE"; return false; }
    if (c.kind == me) { note = me ? "CE CODE EST UNE RÉPONSE" : c.secret == mine.secret ? "C'EST TON PROPRE CODE" : "C'EST UNE INVITATION"; return false; }
    if (!me && c.secret != mine.secret) { note = "RÉPONSE D'UNE AUTRE PARTIE"; return false; }
    if (me) { mine.secret = c.secret; code = mine.text(); }
    target = 0; local = false; got = Addr{}; heard = seen = false; peer[0] = c.pub; peer[1] = c.lan; note.clear(); state = LINKING; linkSince = now; nextSend = 0; return true;
  }
  // Rejoint une partie de la liste.
  bool join(uint32_t id) {
    if (!me || (state != OPENING && state != WAIT_CODE)) return false;
    for (auto& f : found) if (f.id == id) { mine.secret = id; peer[0] = f.at; peer[1] = f.at; got = Addr{}; heard = seen = false; friendUser = f.user; friendMachine = f.machine; local = true; target = 0; note.clear(); code.clear(); state = LINKING; linkSince = now; nextSend = 0; return true; }
    return false;
  }
  // Rejoint le PC dont l'adresse a ete tapee, meme s'il n'apparait pas dans la liste.
  static uint32_t parseIp(const std::string& t) {
    uint32_t v = 0; int n = 0, d = -1; for (size_t i = 0; i <= t.size(); i++) { char c = i < t.size() ? t[i] : '.'; if (c >= '0' && c <= '9') { d = (d < 0 ? 0 : d * 10) + c - '0'; if (d > 255) return 0; } else if (c == '.' && d >= 0 && n < 4) { v = v << 8 | (uint32_t)d; n++; d = -1; } else return 0; }
    return n == 4 && v >> 24 && v >> 24 < 224 ? htonl(v) : 0;
  }
  bool joinIp(const std::string& t) {
    if (!me || (state != OPENING && state != WAIT_CODE)) return false; uint32_t ip = parseIp(t); if (!ip) { note = "ADRESSE IP INCORRECTE"; return false; }
    target = ip; targetSince = now; nextLan = 0; note.clear(); return true;
  }
  bool searching() const { return target != 0; }
  static std::string ipText(uint32_t ip) { uint32_t v = ntohl(ip); return std::to_string(v >> 24) + "." + std::to_string(v >> 16 & 255) + "." + std::to_string(v >> 8 & 255) + "." + std::to_string(v & 255); }
  std::string myIp() const { return mine.lan.ip ? ipText(mine.lan.ip) : ""; }
  static std::string clean(const std::string& t, size_t max) { std::string o; for (char c : t) { if (c >= 'a' && c <= 'z') c -= 32; if (c == '_') c = '-'; if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == ' ') if (o.size() < max) o += c; } return o; }
  // Chacun choisit la sienne, sauf celle de l'ami. Si les deux prennent la meme au meme instant, l'invite passe a la suivante.
  static constexpr int COLORS = 7;
  bool free(int c) const { return c != col[!me]; }
  void setColor(int c) { if ((state == PICK || state == DONE) && !ready && free(c)) { col[me] = c; nextSend = 0; } }
  void again() { if ((state == DONE || state == PICK) && free(col[me])) { ready = true; nextSend = 0; } }

  // L'hote choisit le mode et ses reglages, puis lance la partie ; l'invite les voit changer.
  void setRules(Rules r, bool easier, int pace) { if (me || state != MODE || go) return; r.tidy(); rules = r; easy = easier; speed = pace; nextSend = 0; }
  void launch() { if (!me && state == MODE) { go = true; nextSend = 0; } }

  // A appeler souvent ; stick : directions du joueur. dt en secondes. Vrai si une image au moins a ete jouee.
  bool tick(double dt, uint8_t stick, double factor) {
    now += dt; bool stepped = false; if (sock == INVALID_SOCKET) return false;
    receive(factor); lan();
    if (state == OPENING || state == WAIT_CODE || state == LINKING) stun();
    if (state == OPENING) {
      bool both = mapped[0].ok() && mapped[1].ok(); double age = now - opened;
      if (both || (age > 2 && (mapped[0].ok() || mapped[1].ok())) || age > 6) {
        mine.pub = mapped[0].ok() ? mapped[0] : mapped[1]; strictNat = both && mapped[0].port != mapped[1].port; if (uint32_t ip = localIp()) mine.lan.ip = ip;
        note.clear(); if (!mine.pub.ok()) note = "INTERNET INTROUVABLE"; state = WAIT_CODE; if (!me) code = mine.text();
      }
    } else if (state == LINKING) {
      if (now >= nextSend) { nextSend = now + .1; hello(); if (me && local) knock(); }
      if (me && local && now - linkSince > 7) { note = "PAS DE RÉPONSE DE CE PC"; got = peer[0] = peer[1] = Addr{}; heard = seen = local = false; state = OPENING; opened = now; nextStun = 0; }
      else if (heard && seen) { state = PICK; ready = friendReady = false; lastHeard = now; nextSend = 0; closeLan(); }
    } else if (state == PICK) { // chacun choisit sa couleur ; la partie part quand les deux sont prets
      if (now >= nextSend) { nextSend = now + .05; hello(); }
      if (friendReady && ready && free(col[me])) choose();
    } else if (state == MODE) { // l'invite demarre des qu'il recoit le signal, et ses entrees font demarrer l'hote
      if (now >= nextSend) { nextSend = now + .05; hello(); }
    } else if (state == PLAY) {
      frames += dt * 1e6 / 16500 * g->rate() * s->pace(); if (frames > 4) frames = 4;
      while (frames >= 1) { if (s->step(stick)) { frames -= 1; stallSince = -1; stepped = true; } else { if (stallSince < 0) stallSince = now; frames = 1; break; } }
      tune(factor); if (stepped || now >= nextSend) { nextSend = now + .02; input(); }
      if (s->desync) fail("PARTIES DÉSYNCHRONISÉES"); else if (s->finished()) { state = DONE; ready = friendReady = false; score[0] = s->finalScore[0]; score[1] = s->finalScore[1]; }
    } else if (state == DONE) {
      if (now >= nextSend) { nextSend = now + .1; input(); if (ready) packet(READY, {(uint8_t)(round + 1), (uint8_t)col[me]}); }
      if (ready && friendReady && free(col[me])) choose();
    }
    if ((state == PICK || state == MODE || state == PLAY || state == DONE) && now - lastHeard > 8) fail("CONNEXION PERDUE");
    return stepped;
  }
  int score[2] = {};
  double rtt() const { return ping; }
  int lossPercent() const { return (int)(loss * 100 + .5); }

 private:
  struct Lookup { std::string host[2], port[2]; Addr a[2]; std::atomic<int> done{0}; };
  SOCKET sock = INVALID_SOCKET; std::shared_ptr<Lookup> look; uint8_t tid[2][12]; Addr mapped[2]; Code mine; Addr peer[2], got;
  bool heard = false, seen = false; double opened = 0, nextStun = 0, linkSince = 0, nextSend = 0, lastHeard = 0, frames = 0, ping = .06, jitter = .005, loss = 0, nextTune = 0; bool pinged = false; uint16_t seq = 0, seqMax = 0, seqBase = 0; int seqGot = 0; uint32_t echo = 0; double echoAt = 0;

  static uint32_t random32() {
#ifdef _WIN32
    unsigned v = 0; rand_s(&v); return v;
#else
    static std::random_device d; return d();
#endif
  }
  static void resolve(Lookup& l) {
    for (int i = 0; i < 2; i++) { addrinfo h{}, *r = nullptr; h.ai_family = AF_INET; h.ai_socktype = SOCK_DGRAM; if (!getaddrinfo(l.host[i].c_str(), l.port[i].c_str(), &h, &r) && r) { auto* a = (sockaddr_in*)r->ai_addr; l.a[i] = {a->sin_addr.s_addr, ntohs(a->sin_port)}; freeaddrinfo(r); } l.done = i + 1; }
  }
  static void startLookup(std::shared_ptr<Lookup> l) {
#ifdef _WIN32
    auto* p = new std::shared_ptr<Lookup>(l); HANDLE t = CreateThread(0, 0, [](void* u) -> DWORD { auto* q = (std::shared_ptr<Lookup>*)u; resolve(**q); delete q; return 0; }, p, 0, 0); if (t) CloseHandle(t); else delete p;
#else
    std::thread([l] { resolve(*l); }).detach();
#endif
  }
  void sendTo(const Addr& a, const uint8_t* p, size_t n) { if (!a.ok()) return; sockaddr_in t{}; t.sin_family = AF_INET; t.sin_addr.s_addr = a.ip; t.sin_port = htons(a.port); sendto(sock, (const char*)p, (int)n, 0, (sockaddr*)&t, sizeof t); }
  // ---- reseau local
  SOCKET lanSock = INVALID_SOCKET; double nextLan = 0, targetSince = 0; uint32_t target = 0;
  static void setup(SOCKET k) {
#ifdef _WIN32
    u_long nb = 1; ioctlsocket(k, FIONBIO, &nb);
#else
    fcntl(k, F_SETFL, O_NONBLOCK);
#endif
    int on = 1; setsockopt(k, SOL_SOCKET, SO_BROADCAST, (const char*)&on, sizeof on);
  }
  void openLan() {
    closeLan(); lanSock = socket(AF_INET, SOCK_DGRAM, 0); if (lanSock == INVALID_SOCKET) return; setup(lanSock);
    for (int i = 0; i < LAN_PORTS; i++) { sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons((uint16_t)(LAN_PORT + i)); if (!bind(lanSock, (sockaddr*)&a, sizeof a)) return; }
    closeLan();
  }
  void closeLan() { if (lanSock != INVALID_SOCKET) closesocket(lanSock); lanSock = INVALID_SOCKET; }
  // Adresses privees seulement (et celles des reseaux virtuels Hamachi et Radmin) : le nom n'est jamais donne a internet.
  static bool nearby(uint32_t ip) { uint32_t v = ntohl(ip), a = v >> 24, b = v >> 16 & 255; return a == 10 || a == 127 || (a == 172 && b >= 16 && b < 32) || (a == 192 && b == 168) || (a == 169 && b == 254) || (a == 100 && b >= 64 && b < 128) || a == 25 || a == 26; }
  // Adresses de diffusion de chaque carte reseau (Wi-Fi, cable...), plus ce PC lui-meme.
  static std::vector<uint32_t> everyone(SOCKET k, uint32_t* first = nullptr) {
    std::vector<uint32_t> o = {htonl(0xFFFFFFFF), htonl(0x7F000001)}; (void)k;
#ifdef _WIN32
    INTERFACE_INFO a[32]; DWORD got = 0; if (!WSAIoctl(k, SIO_GET_INTERFACE_LIST, 0, 0, a, sizeof a, &got, 0, 0)) for (DWORD i = 0; i < got / sizeof a[0]; i++) {
      uint32_t ip = a[i].iiAddress.AddressIn.sin_addr.s_addr, mask = a[i].iiNetmask.AddressIn.sin_addr.s_addr; if (!(a[i].iiFlags & IFF_UP) || (a[i].iiFlags & IFF_LOOPBACK) || !ip || !mask || mask == 0xFFFFFFFF || !nearby(ip)) continue;
      if (first && !*first) *first = ip; o.push_back(ip | ~mask); }
#else
    (void)first;
#endif
    return o;
  }
  static void header(std::vector<uint8_t>& b, Type t) { b = {'P', 'M', 9, (uint8_t)t}; }
  void names(std::vector<uint8_t>& b, bool all = true) const { for (auto* t : {&user, &machine}) { std::string c = t == &machine && !all ? "" : clean(*t, 26); // le nom du PC reste sur le reseau local
      b.push_back((uint8_t)c.size()); b.insert(b.end(), c.begin(), c.end()); } }
  static bool readNames(const uint8_t* p, int n, std::string& u, std::string& m) {
    std::string* o[2] = {&u, &m}; int at = 0; for (int i = 0; i < 2; i++) { if (at >= n || p[at] > 26 || at + 1 + p[at] > n) return false; *o[i] = clean(std::string((const char*)p + at + 1, p[at]), i ? 15 : 26); at += 1 + p[at]; } if (u.empty()) u = "PLAYER"; if (m.empty()) m = "PC"; return true;
  }
  std::vector<uint8_t> announce() const { std::vector<uint8_t> b; header(b, ANNOUNCE); Session::w32(b, mine.secret); b.push_back((uint8_t)mine.lan.port); b.push_back((uint8_t)(mine.lan.port >> 8)); b.push_back(easy); b.push_back((uint8_t)speed); names(b); return b; }
  void sendFrom(SOCKET k, uint32_t ip, int port, const std::vector<uint8_t>& b) { sockaddr_in t{}; t.sin_family = AF_INET; t.sin_addr.s_addr = ip; t.sin_port = htons((uint16_t)port); sendto(k, (const char*)b.data(), (int)b.size(), 0, (sockaddr*)&t, sizeof t); }
  // Le createur s'annonce et l'autre demande : il suffit que le pare-feu d'un des deux PC laisse passer le jeu.
  void lan() {
    if (lanSock == INVALID_SOCKET || state > LINKING) return; bool search = me && (state == OPENING || state == WAIT_CODE);
    uint8_t b[600]; sockaddr_in f; for (int k = 0; k < 200; k++) {
      socklen_t_ fl = sizeof f; int n = (int)recvfrom(lanSock, (char*)b, sizeof b, 0, (sockaddr*)&f, &fl);
      if (n < 0) {
#ifdef _WIN32
        if (WSAGetLastError() == WSAEWOULDBLOCK) break; continue;
#else
        break;
#endif
      }
      uint32_t ip = f.sin_addr.s_addr; if (n < 4 || b[0] != 'P' || b[1] != 'M' || b[2] != 9 || !(nearby(ip) || (target && ip == target))) continue;
      if (b[3] == QUERY && !me) sendFrom(lanSock, ip, ntohs(f.sin_port), announce());
      else if (b[3] == ANNOUNCE && search && n > 12) {
        Found x; x.id = Session::r32(b + 4); x.at = {ip, (uint16_t)(b[8] | b[9] << 8)}; x.easy = b[10] & 1; x.speed = b[11] > 2 ? 1 : b[11]; x.seen = now; if (!x.at.port || !readNames(b + 12, n - 12, x.user, x.machine)) continue;
        Found* old = nullptr; for (auto& y : found) if (y.id == x.id) old = &y;
        if (old) { bool self = ntohl(old->at.ip) >> 24 == 127; if (!(self || x.at.ip == old->at.ip || ip == target)) x.at = old->at; *old = x; } else if (found.size() < 32) found.push_back(x); else continue;
        if (target && ip == target) { join(x.id); return; }
      }
    }
    for (size_t i = 0; i < found.size();) if (now - found[i].seen > 4) found.erase(found.begin() + i); else i++;
    if (target && now - targetSince > 4) { target = 0; note = "PERSONNE À CETTE IP"; }
    if (now < nextLan || (me && !search)) return; nextLan = now + (target ? .3 : 1); std::vector<uint8_t> q; if (me) header(q, QUERY); else q = announce();
    auto to = everyone(sock); if (target) to.push_back(target); for (uint32_t ip : to) for (int i = 0; i < LAN_PORTS; i++) sendFrom(me ? lanSock : sock, ip, LAN_PORT + i, q);
  }
  void knock() { if (lanSock == INVALID_SOCKET) return; std::vector<uint8_t> b; header(b, KNOCK); Session::w32(b, mine.secret); b.push_back((uint8_t)mine.lan.port); b.push_back((uint8_t)(mine.lan.port >> 8)); sendFrom(lanSock, peer[0].ip, peer[0].port, b); }
  uint32_t localIp() { // adresse de la carte reseau qui mene a internet ; aucun paquet n'est envoye
    uint32_t card = 0; everyone(sock, &card); Addr to = look->done > 0 && look->a[0].ok() ? look->a[0] : Addr{htonl(0x08080808), 53}; SOCKET k = socket(AF_INET, SOCK_DGRAM, 0); if (k == INVALID_SOCKET) return 0;
    sockaddr_in t{}, m{}; t.sin_family = AF_INET; t.sin_addr.s_addr = to.ip; t.sin_port = htons(to.port); socklen_t_ n = sizeof m; if (!connect(k, (sockaddr*)&t, sizeof t)) getsockname(k, (sockaddr*)&m, &n); closesocket(k); return m.sin_addr.s_addr ? m.sin_addr.s_addr : card;
  }
  void stun() { // au debut, puis toutes les 15 s pour que la box garde le passage ouvert
    if (now < nextStun) return; bool all = mapped[0].ok() && mapped[1].ok(); nextStun = now + (state == OPENING && !all ? .4 : 15);
    int d = look->done; for (int i = 0; i < d; i++) { uint8_t b[20] = {0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42}; memcpy(b + 8, tid[i], 12); sendTo(look->a[i], b, 20); }
  }
  void readStun(const uint8_t* p, int n) {
    int k = !memcmp(p + 8, tid[0], 12) ? 0 : !memcmp(p + 8, tid[1], 12) ? 1 : -1; if (k < 0 || p[0] != 1 || p[1] != 1) return;
    for (int o = 20; o + 4 <= n;) { int type = p[o] << 8 | p[o + 1], len = p[o + 2] << 8 | p[o + 3]; if (o + 4 + len > n) return;
      if (type == 0x20 && len >= 8 && p[o + 5] == 1) { uint8_t ip[4]; for (int i = 0; i < 4; i++) ip[i] = p[o + 8 + i] ^ p[4 + i]; memcpy(&mapped[k].ip, ip, 4); mapped[k].port = (uint16_t)((p[o + 6] ^ 0x21) << 8 | (p[o + 7] ^ 0x12)); return; }
      o += 4 + ((len + 3) & ~3); }
  }
  void packet(Type t, const std::vector<uint8_t>& body) {
    std::vector<uint8_t> b = {'P', 'M', 9, (uint8_t)t}; Session::w32(b, mine.secret); b.insert(b.end(), body.begin(), body.end());
    if (got.ok()) sendTo(got, b.data(), b.size()); else for (int i = 0; i < 2; i++) if (i == 0 || !(peer[1] == peer[0])) sendTo(peer[i], b.data(), b.size());
  }
  uint32_t ms() const { return (uint32_t)(now * 1000) + 1; }
  void clock(std::vector<uint8_t>& b) { Session::w32(b, ms()); Session::w32(b, echo ? echo + (uint32_t)((now - echoAt) * 1000) : 0); }
  void readClock(const uint8_t* p) {
    uint32_t e = Session::r32(p + 4); if (e) { double r = (int32_t)(ms() - e) / 1000.0; if (r >= 0 && r < 3) { if (!pinged) { pinged = true; ping = r; } jitter += (fabs(r - ping) - jitter) * .05; ping += (r - ping) * .08; } }
    echo = Session::r32(p); echoAt = now;
  }
  void hello() { std::vector<uint8_t> b = {(uint8_t)heard, (uint8_t)easy, (uint8_t)speed, (uint8_t)col[me], (uint8_t)ready,
    (uint8_t)round, (uint8_t)go, rules.mode, rules.lives, rules.level, rules.rounds[rules.mode], rules.ghosts[rules.mode]}; clock(b); packet(HELLO, b); b.clear(); names(b, local); packet(NAME, b); }
  // [manche][couleur][numero][horloge][echo] puis les entrees ; chaque message repete toutes celles qui n'ont pas ete confirmees
  void input() { std::vector<uint8_t> b = {(uint8_t)round, (uint8_t)col[me], (uint8_t)seq, (uint8_t)(seq >> 8)}; seq++; clock(b); s->write(b); packet(INPUT, b); }
  int wanted(double factor) const { int d = (int)ceil((ping / 2 + jitter) / .0165 * factor - .3); return d < 1 ? 1 : d > 4 ? 4 : d; }
  // Une fois par seconde : retard des touches adapte au reseau, et mesure des pertes.
  void tune(double factor) {
    if (now < nextTune) return; nextTune = now + 1; int w = wanted(factor); if (w > s->delay) s->delay++; else if (w < s->delay - 1) s->delay--;
    int sent = (uint16_t)(seqMax - seqBase); if (sent > 20) { double l = 1 - (double)seqGot / sent; loss += ((l < 0 ? 0 : l) - loss) * .3; } seqBase = seqMax; seqGot = 0;
  }

  void receive(double factor) {
    uint8_t b[600]; sockaddr_in f; for (int k = 0; k < 200; k++) {
      socklen_t_ fl = sizeof f; int n = (int)recvfrom(sock, (char*)b, sizeof b, 0, (sockaddr*)&f, &fl);
      if (n < 0) {
#ifdef _WIN32
        if (WSAGetLastError() == WSAEWOULDBLOCK) return; continue; // un refus de l'autre cote n'arrete pas la reception
#else
        return;
#endif
      }
      if (n >= 20 && b[4] == 0x21 && b[5] == 0x12 && b[6] == 0xA4 && b[7] == 0x42) { readStun(b, n); continue; }
      if (n < 8 || b[0] != 'P' || b[1] != 'M' || b[2] != 9 || state == LOST || Session::r32(b + 4) != mine.secret) continue;
      Addr from{f.sin_addr.s_addr, ntohs(f.sin_port)};
      if (!me && state <= LINKING && nearby(from.ip) && ((b[3] == KNOCK && n == 10) || (b[3] == HELLO && state < LINKING))) { // un joueur du reseau local a choisi cette partie
        if (b[3] == KNOCK) { from.port = (uint16_t)(b[8] | b[9] << 8); if (!from.port) continue; } if (state < LINKING || !got.ok()) got = from; local = true; note.clear(); state = LINKING; nextSend = 0; if (b[3] == KNOCK) continue;
      }
      if (state < LINKING || b[3] == KNOCK) continue;
      if (!got.ok()) got = from; else if (!(got == from) && state != LINKING) continue;
      got = from; lastHeard = now; handle(b[3], b + 8, n - 8, factor); if (state == LOST) return;
    }
  }
  void handle(int type, const uint8_t* p, int n, double factor) {
    if (type == HELLO && n == 20) {
      if ((state != LINKING && state != PICK && state != MODE && state != DONE) || p[5] != (uint8_t)round) return;
      heard = true; if (p[0]) seen = true; readClock(p + 12);
      if (me) { easy = p[1] & 1; speed = p[2] > 2 ? 1 : p[2]; } theirs(p[3]); if (state == PICK || state == DONE) friendReady = p[4] && free(col[me]);
      if (me && state != DONE && p[7] < Rules::MODES) { rules.mode = p[7]; rules.lives = p[8]; rules.level = p[9]; rules.rounds[p[7]] = p[10]; rules.ghosts[p[7]] = p[11]; rules.tidy(); if (state == MODE && p[6]) begin(round + 1); }
    } else if (type == NAME) { std::string u, m; if (readNames(p, n, u, m)) { friendUser = u; friendMachine = m; }
    } else if (type == INPUT && n > 12) {
      if (state == MODE && go && p[0] == (uint8_t)(round + 1)) { begin(round + 1); return; }
      if (s && p[0] == (uint8_t)round) theirs(p[1]);
      if (!s || p[0] != (uint8_t)round || state != PLAY) return;
      uint16_t q = (uint16_t)(p[2] | p[3] << 8); if ((int16_t)(q - seqMax) > 0) seqMax = q; seqGot++;
      readClock(p + 4); s->read(p + 12, n - 12, ping / 2 / .0165 * factor);
    } else if (type == READY && n == 2) { if (state == DONE && p[0] == (uint8_t)(round + 1)) { theirs(p[1]); friendReady = free(col[me]); } }
    else if (type == BYE) fail("TON AMI A QUITTÉ");
  }
  void theirs(int c) { // couleur de l'ami ; en cas de doublon, l'hote garde la sienne
    if (c >= COLORS) return; col[!me] = c; if (me && c == col[1] && state != PLAY) { col[1] = (c + 1) % COLORS; ready = false; }
  }
  void choose() { state = MODE; go = false; nextSend = 0; lastHeard = now; }
  void begin(int r) {
    round = r; go = false; g->load(*g->pristine); g->start(1, easy && rules.mode == Rules::NORMAL, true, &rules); s.reset(new Session(g, me)); s->delay = wanted(1); state = PLAY; frames = 0; seq = seqMax = seqBase = 0; seqGot = 0; nextTune = now + 1; playSince = now; stallSince = -1; lastHeard = now; nextSend = 0; ready = friendReady = false; started = true;
  }
  void fail(const char* why) { closeLan(); lost = why; state = LOST; closesocket(sock); sock = INVALID_SOCKET; s.reset(); }
 public:
  bool started = false; // vrai a chaque debut de manche : l'appelant prepare le son
};

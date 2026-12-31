#pragma once
// win32/lan_sync.hpp
// Hot Sync over the local network for the desktop app. Same HTTP protocol as
// the web and Android apps:
//   GET  /arke/info     -> device info
//   GET  /arke/archive  -> archive ZIP     (needs X-Arke-Code)
//   POST /arke/archive  -> merge archive   (needs X-Arke-Code)
// The store itself is only touched on the UI thread: worker threads ask the
// window to export or merge through WM_ARKE_SYNC_EXCHANGE.

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <string>
#include <thread>
#include <vector>

namespace arke_win {

constexpr int kSyncPort = 47821;
constexpr int kSyncDiscoveryPort = 47822;
constexpr UINT WM_ARKE_SYNC_EXCHANGE = WM_APP + 11;
constexpr UINT WM_ARKE_SYNC_STATUS = WM_APP + 12;
constexpr UINT WM_ARKE_SYNC_FOUND = WM_APP + 13;

struct SyncExchange {
  bool import = false;
  int op = 0; // 0 export, 1 import, 2 stamp
  std::vector<uint8_t> body;
  std::vector<uint8_t> archive;
  std::string stamp;
  std::string error;
  int count = 0;
  bool ok = false;
};

struct DiscoveredHost {
  std::string name;
  std::string host;
  int port = kSyncPort;
};

inline std::string isoNow() {
  std::time_t t = std::time(nullptr);
  std::tm tm{};
  gmtime_s(&tm, &t);
  char buf[32];
  std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
  return buf;
}

inline std::string localHostName() {
  char host[256] = {};
  if (gethostname(host, sizeof(host)) != 0 || !host[0]) return "Windows device";
  std::string h(host);
  std::string clean;
  for (char c : h) clean.push_back(std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' ? c : ' ');
  if (clean == "localhost" || clean.empty()) return "Windows device";
  return clean;
}

inline bool initWinsock() {
  WSADATA wsa{};
  return WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
}

inline void cleanupWinsock() { WSACleanup(); }

inline std::vector<std::string> localIPv4Addresses() {
  std::vector<std::string> out;
  char host[256] = {};
  if (gethostname(host, sizeof(host)) != 0) return out;
  addrinfo hints{};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* res = nullptr;
  if (getaddrinfo(host, nullptr, &hints, &res) != 0) return out;
  for (addrinfo* p = res; p; p = p->ai_next) {
    auto* sin = reinterpret_cast<sockaddr_in*>(p->ai_addr);
    char buf[INET_ADDRSTRLEN] = {};
    if (inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof(buf))) {
      std::string ip(buf);
      if (ip.rfind("127.", 0) != 0 && std::find(out.begin(), out.end(), ip) == out.end()) out.push_back(ip);
    }
  }
  freeaddrinfo(res);
  if (out.empty()) out.push_back("127.0.0.1");
  return out;
}

inline bool sendAll(SOCKET s, const char* data, size_t len) {
  size_t sent = 0;
  while (sent < len) {
    int n = send(s, data + sent, static_cast<int>(std::min<size_t>(len - sent, 1u << 20)), 0);
    if (n <= 0) return false;
    sent += static_cast<size_t>(n);
  }
  return true;
}

inline std::string httpResponse(int status, const char* reason, const char* contentType, const std::string& body) {
  std::string head = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\n";
  head += std::string("Content-Type: ") + contentType + "\r\n";
  head += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  head += "Access-Control-Allow-Origin: *\r\n";
  head += "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n";
  head += "Access-Control-Allow-Headers: Content-Type, X-Arke-Code\r\n";
  head += "Connection: close\r\n\r\n";
  return head + body;
}

inline std::string headerValue(const std::string& head, const std::string& nameLower) {
  size_t pos = 0;
  while (pos < head.size()) {
    size_t nl = head.find("\r\n", pos);
    std::string line = nl == std::string::npos ? head.substr(pos) : head.substr(pos, nl - pos);
    pos = nl == std::string::npos ? head.size() : nl + 2;
    auto colon = line.find(':');
    if (colon == std::string::npos) continue;
    std::string k = line.substr(0, colon);
    for (auto& ch : k) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (k == nameLower) {
      std::string v = line.substr(colon + 1);
      size_t a = v.find_first_not_of(" \t");
      size_t b = v.find_last_not_of(" \t\r");
      if (a == std::string::npos) return "";
      return v.substr(a, b - a + 1);
    }
  }
  return "";
}

class LanSyncServer {
public:
  std::string code;
  int port = 0;

  bool running() const { return running_.load(); }

  bool start(HWND hwnd, int preferredPort = kSyncPort) {
    if (running()) return true;
    hwnd_ = hwnd;
    udpSock_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (udpSock_ != INVALID_SOCKET) {
      BOOL yes = TRUE;
      setsockopt(udpSock_, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&yes), sizeof(yes));
    }
    srand(static_cast<unsigned>(GetTickCount64() ^ GetCurrentProcessId() ^ static_cast<unsigned>(rand())));
    code = std::to_string(100000 + rand() % 900000);
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return false;
    BOOL yes = TRUE;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<u_short>(preferredPort));
    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
      addr.sin_port = 0;
      if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        closesocket(s);
        return false;
      }
    }
    if (listen(s, 8) != 0) {
      closesocket(s);
      return false;
    }
    sockaddr_in bound{};
    int blen = static_cast<int>(sizeof(bound));
    getsockname(s, reinterpret_cast<sockaddr*>(&bound), &blen);
    port = ntohs(bound.sin_port);
    listenSock_ = s;
    running_.store(true);
    worker_ = std::thread([this]() { run(); });
    return true;
  }

  void stop() {
    if (!running_.exchange(false)) return;
    if (listenSock_ != INVALID_SOCKET) {
      closesocket(listenSock_);
      listenSock_ = INVALID_SOCKET;
    }
    if (worker_.joinable()) worker_.join();
    if (udpSock_ != INVALID_SOCKET) {
      closesocket(udpSock_);
      udpSock_ = INVALID_SOCKET;
    }
  }

private:
  HWND hwnd_ = nullptr;
  std::atomic<bool> running_{false};
  SOCKET listenSock_ = INVALID_SOCKET;
  SOCKET udpSock_ = INVALID_SOCKET;
  std::thread worker_;

  bool exchange(SyncExchange& ex) {
    if (!hwnd_) return false;
    DWORD_PTR res = 0;
    LRESULT ok = SendMessageTimeoutW(hwnd_, WM_ARKE_SYNC_EXCHANGE, 0, reinterpret_cast<LPARAM>(&ex),
                                     SMTO_ABORTIFHUNG, 20000, &res);
    return ok != 0 && ex.ok;
  }

  void announce() {
    if (udpSock_ == INVALID_SOCKET) return;
    std::string msg = "ARKESYNC1\t" + localHostName() + "\t" + std::to_string(port);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(static_cast<u_short>(kSyncDiscoveryPort));
    to.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    sendto(udpSock_, msg.data(), static_cast<int>(msg.size()), 0, reinterpret_cast<sockaddr*>(&to), sizeof(to));
    to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sendto(udpSock_, msg.data(), static_cast<int>(msg.size()), 0, reinterpret_cast<sockaddr*>(&to), sizeof(to));
  }

  void run() {
    ULONGLONG lastAnnounce = 0;
    while (running_.load()) {
      if (listenSock_ == INVALID_SOCKET) break;
      ULONGLONG now = GetTickCount64();
      if (now - lastAnnounce >= 1500) {
        lastAnnounce = now;
        announce();
      }
      fd_set rfds;
      FD_ZERO(&rfds);
      FD_SET(listenSock_, &rfds);
      timeval tv{0, 200000};
      int sel = select(0, &rfds, nullptr, nullptr, &tv);
      if (sel <= 0) continue;
      SOCKET c = accept(listenSock_, nullptr, nullptr);
      if (c == INVALID_SOCKET) continue;
      handle(c);
      closesocket(c);
    }
  }

  void handle(SOCKET c) {
    DWORD timeout = 15000;
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    std::string req;
    char buf[32768];
    size_t headerEnd = std::string::npos;
    while (req.size() < (64u << 20)) {
      int n = recv(c, buf, sizeof(buf), 0);
      if (n <= 0) break;
      req.append(buf, static_cast<size_t>(n));
      headerEnd = req.find("\r\n\r\n");
      if (headerEnd != std::string::npos) break;
    }
    if (headerEnd == std::string::npos) {
      auto r = httpResponse(400, "Bad Request", "application/json", "{\"ok\":false}");
      sendAll(c, r.data(), r.size());
      return;
    }
    std::string head = req.substr(0, headerEnd);
    std::string firstLine = head.substr(0, head.find("\r\n"));
    size_t sp1 = firstLine.find(' ');
    size_t sp2 = sp1 == std::string::npos ? std::string::npos : firstLine.find(' ', sp1 + 1);
    std::string method = sp1 == std::string::npos ? "" : firstLine.substr(0, sp1);
    std::string target = sp2 == std::string::npos ? "" : firstLine.substr(sp1 + 1, sp2 - sp1 - 1);
    std::string path = target.substr(0, target.find('?'));
    std::string queryCode;
    auto q = target.find('?');
    if (q != std::string::npos) {
      std::string qs = target.substr(q + 1);
      auto pos = qs.find("code=");
      if (pos != std::string::npos) {
        size_t end = qs.find('&', pos);
        queryCode = qs.substr(pos + 5, end == std::string::npos ? std::string::npos : end - (pos + 5));
      }
    }
    std::string headerCode = headerValue(head, "x-arke-code");

    size_t contentLen = 0;
    try {
      std::string cl = headerValue(head, "content-length");
      if (!cl.empty()) contentLen = static_cast<size_t>(std::stoull(cl));
    } catch (...) {
      contentLen = 0;
    }
    std::string body = req.substr(headerEnd + 4);
    while (body.size() < contentLen && body.size() < (512u << 20)) {
      int n = recv(c, buf, sizeof(buf), 0);
      if (n <= 0) break;
      body.append(buf, static_cast<size_t>(n));
    }
    if (body.size() > contentLen) body.resize(contentLen);

    if (method == "OPTIONS") {
      auto r = httpResponse(204, "No Content", "text/plain", "");
      sendAll(c, r.data(), r.size());
      return;
    }
    if (method == "GET" && path == "/arke/info") {
      std::string stamp;
      SyncExchange ex;
      ex.op = 2;
      if (exchange(ex)) stamp = ex.stamp;
      std::string bodyJson = "{\"app\":\"ark-e\",\"protocol\":1,\"version\":\"3.0.0\",\"name\":\"" + localHostName() +
                             "\",\"stamp\":\"" + stamp + "\"}";
      auto r = httpResponse(200, "OK", "application/json", bodyJson);
      sendAll(c, r.data(), r.size());
      return;
    }
    if (path != "/arke/archive") {
      auto r = httpResponse(404, "Not Found", "application/json", "{\"ok\":false,\"error\":\"not found\"}");
      sendAll(c, r.data(), r.size());
      return;
    }
    std::string given = !headerCode.empty() ? headerCode : queryCode;
    if (given != code) {
      auto r = httpResponse(403, "Forbidden", "application/json", "{\"ok\":false,\"error\":\"bad code\"}");
      sendAll(c, r.data(), r.size());
      return;
    }
    if (method == "GET") {
      SyncExchange ex;
      ex.import = false;
      if (!exchange(ex)) {
        auto r = httpResponse(500, "Internal Server Error", "application/json", "{\"ok\":false}");
        sendAll(c, r.data(), r.size());
        return;
      }
      std::string bin(reinterpret_cast<const char*>(ex.archive.data()), ex.archive.size());
      auto r = httpResponse(200, "OK", "application/zip", bin);
      sendAll(c, r.data(), r.size());
      return;
    }
    if (method == "POST") {
      SyncExchange ex;
      ex.import = true;
      ex.body.assign(body.begin(), body.end());
      bool ok = exchange(ex);
      auto r = httpResponse(ok ? 200 : 400, ok ? "OK" : "Bad Request", "application/json",
                            ok ? "{\"ok\":true}" : "{\"ok\":false}");
      sendAll(c, r.data(), r.size());
      return;
    }
    auto r = httpResponse(405, "Method Not Allowed", "application/json", "{\"ok\":false}");
    sendAll(c, r.data(), r.size());
  }
};

struct ParsedAddress {
  std::string host;
  int port = kSyncPort;
};

inline ParsedAddress parseSyncAddress(const std::string& raw) {
  std::string s = raw;
  size_t a = s.find_first_not_of(" \t\r\n");
  size_t b = s.find_last_not_of(" \t\r\n");
  if (a == std::string::npos) return {};
  s = s.substr(a, b - a + 1);
  auto scheme = s.find("://");
  if (scheme != std::string::npos) s = s.substr(scheme + 3);
  while (!s.empty() && s.back() == '/') s.pop_back();
  ParsedAddress out;
  auto colon = s.rfind(':');
  if (colon != std::string::npos && s.find(':') == colon) {
    out.host = s.substr(0, colon);
    try {
      out.port = std::stoi(s.substr(colon + 1));
    } catch (...) {
      out.port = kSyncPort;
    }
  } else {
    out.host = s;
  }
  return out;
}

inline bool httpRequest(const ParsedAddress& addr, const std::string& method, const std::string& path,
                        const std::string& code, const std::vector<uint8_t>& body, int& statusOut,
                        std::vector<uint8_t>& bodyOut, std::string& error) {
  SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (s == INVALID_SOCKET) {
    error = "socket failed";
    return false;
  }
  DWORD timeout = 60000;
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
  setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
  sockaddr_in sa{};
  sa.sin_family = AF_INET;
  sa.sin_port = htons(static_cast<u_short>(addr.port));
  if (inet_pton(AF_INET, addr.host.c_str(), &sa.sin_addr) != 1) {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    if (getaddrinfo(addr.host.c_str(), nullptr, &hints, &res) != 0 || !res) {
      closesocket(s);
      error = "bad address";
      return false;
    }
    sa.sin_addr = reinterpret_cast<sockaddr_in*>(res->ai_addr)->sin_addr;
    freeaddrinfo(res);
  }
  if (connect(s, reinterpret_cast<sockaddr*>(&sa), sizeof(sa)) != 0) {
    closesocket(s);
    error = "cannot reach device";
    return false;
  }
  std::string req = method + " " + path + " HTTP/1.1\r\nHost: " + addr.host + ":" + std::to_string(addr.port) + "\r\n";
  req += "X-Arke-Code: " + code + "\r\n";
  if (!body.empty()) {
    req += "Content-Type: application/zip\r\nContent-Length: " + std::to_string(body.size()) + "\r\n";
  }
  req += "Connection: close\r\n\r\n";
  bool sent = sendAll(s, req.data(), req.size());
  if (sent && !body.empty()) sent = sendAll(s, reinterpret_cast<const char*>(body.data()), body.size());
  if (!sent) {
    closesocket(s);
    error = "send failed";
    return false;
  }
  std::string resp;
  char buf[65536];
  for (;;) {
    int n = recv(s, buf, sizeof(buf), 0);
    if (n <= 0) break;
    resp.append(buf, static_cast<size_t>(n));
    if (resp.size() > (512u << 20)) break;
  }
  closesocket(s);
  auto he = resp.find("\r\n\r\n");
  if (he == std::string::npos) {
    error = "bad response";
    return false;
  }
  std::string head = resp.substr(0, he);
  statusOut = 0;
  auto sp = head.find(' ');
  if (sp != std::string::npos) {
    try {
      statusOut = std::stoi(head.substr(sp + 1, 3));
    } catch (...) {
      statusOut = 0;
    }
  }
  bodyOut.assign(resp.begin() + static_cast<std::ptrdiff_t>(he + 4), resp.end());
  return true;
}

inline bool requestExchange(HWND hwnd, SyncExchange& ex) {
  DWORD_PTR res = 0;
  LRESULT ok = SendMessageTimeoutW(hwnd, WM_ARKE_SYNC_EXCHANGE, 0, reinterpret_cast<LPARAM>(&ex),
                                   SMTO_ABORTIFHUNG, 30000, &res);
  return ok != 0 && ex.ok;
}

inline std::string jsonField(const std::string& json, const std::string& key) {
  std::string pat = "\"" + key + "\":\"";
  auto pos = json.find(pat);
  if (pos == std::string::npos) return "";
  pos += pat.size();
  auto end = json.find('"', pos);
  if (end == std::string::npos) return "";
  return json.substr(pos, end - pos);
}

// Listens for UDP broadcasts from Hot Sync hosts for a short time.
inline std::vector<DiscoveredHost> discoverSyncHosts(int timeoutMs = 2200) {
  std::vector<DiscoveredHost> out;
  SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (s == INVALID_SOCKET) return out;
  BOOL yes = TRUE;
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(static_cast<u_short>(kSyncDiscoveryPort));
  if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
    closesocket(s);
    return out;
  }
  ULONGLONG end = GetTickCount64() + static_cast<ULONGLONG>(timeoutMs);
  while (GetTickCount64() < end) {
    fd_set rfds;
    FD_ZERO(&rfds);
    FD_SET(s, &rfds);
    timeval tv{0, 150000};
    if (select(0, &rfds, nullptr, nullptr, &tv) <= 0) continue;
    char buf[512];
    sockaddr_in from{};
    int flen = static_cast<int>(sizeof(from));
    int n = recvfrom(s, buf, sizeof(buf) - 1, 0, reinterpret_cast<sockaddr*>(&from), &flen);
    if (n <= 0) continue;
    buf[n] = 0;
    std::string msg(buf);
    if (msg.rfind("ARKESYNC1\t", 0) != 0) continue;
    size_t t1 = msg.find('\t');
    size_t t2 = msg.find('\t', t1 + 1);
    if (t1 == std::string::npos || t2 == std::string::npos) continue;
    std::string name = msg.substr(t1 + 1, t2 - t1 - 1);
    int port = kSyncPort;
    try {
      port = std::stoi(msg.substr(t2 + 1));
    } catch (...) {
      port = kSyncPort;
    }
    char ip[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, &from.sin_addr, ip, sizeof(ip));
    std::string ipStr(ip);
    bool dup = false;
    for (const auto& h : out) {
      if (h.host == ipStr && h.port == port && h.name == name) dup = true;
    }
    if (!dup) out.push_back({name, ipStr, port});
  }
  closesocket(s);
  return out;
}

struct SyncOutcome {
  std::string err;
  std::string stamp;
  int count = 0;
  bool skipped = false;
};

// Runs a full two-way sync on the calling (background) thread.
// A known device with the same archive stamp is skipped (no data moves).
inline SyncOutcome runTwoWaySync(HWND hwnd, const std::string& address, const std::string& code,
                                 const std::string& knownStamp, const std::string& knownCode) {
  SyncOutcome out;
  ParsedAddress addr = parseSyncAddress(address);
  if (addr.host.empty()) {
    out.err = "bad address";
    return out;
  }
  std::string pairCode = code;
  size_t a = pairCode.find_first_not_of(" \t\r\n");
  size_t b = pairCode.find_last_not_of(" \t\r\n");
  pairCode = a == std::string::npos ? "" : pairCode.substr(a, b - a + 1);
  if (pairCode.empty()) {
    out.err = "pairing code is empty";
    return out;
  }

  int status = 0;
  std::vector<uint8_t> infoBody;
  std::string err;
  std::string infoStamp;
  if (httpRequest(addr, "GET", "/arke/info", "", {}, status, infoBody, err) && status == 200) {
    infoStamp = jsonField(std::string(infoBody.begin(), infoBody.end()), "stamp");
  }
  if (!infoStamp.empty() && infoStamp == knownStamp && knownCode == pairCode) {
    out.skipped = true;
    out.stamp = infoStamp;
    return out;
  }

  std::vector<uint8_t> hostArchive;
  if (!httpRequest(addr, "GET", "/arke/archive", pairCode, {}, status, hostArchive, err)) {
    out.err = err;
    return out;
  }
  if (status == 403) {
    out.err = "wrong pairing code";
    return out;
  }
  if (status != 200) {
    out.err = "HTTP " + std::to_string(status);
    return out;
  }

  SyncExchange imp;
  imp.op = 1;
  imp.import = true;
  imp.body = std::move(hostArchive);
  if (!requestExchange(hwnd, imp)) {
    out.err = "import failed";
    return out;
  }
  out.count = imp.count;

  SyncExchange exp;
  exp.op = 0;
  exp.import = false;
  if (!requestExchange(hwnd, exp)) {
    out.err = "export failed";
    return out;
  }

  std::vector<uint8_t> respBody;
  if (!httpRequest(addr, "POST", "/arke/archive", pairCode, exp.archive, status, respBody, err)) {
    out.err = err;
    return out;
  }
  if (status == 403) {
    out.err = "wrong pairing code";
    return out;
  }
  if (status != 200) {
    out.err = "HTTP " + std::to_string(status);
    return out;
  }

  std::vector<uint8_t> info2;
  if (httpRequest(addr, "GET", "/arke/info", "", {}, status, info2, err) && status == 200) {
    out.stamp = jsonField(std::string(info2.begin(), info2.end()), "stamp");
  } else {
    out.stamp = infoStamp;
  }
  return out;
}

} // namespace arke_win

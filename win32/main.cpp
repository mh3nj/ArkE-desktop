#include <random>
#include <unordered_map>

#include "dialogs.hpp"
#include "win_common.hpp"

#ifndef IDI_ARKE_ICON
#define IDI_ARKE_ICON 101
#endif
#ifndef IDR_LOGO_MARK
#define IDR_LOGO_MARK 102
#endif

namespace {

constexpr UINT WM_TRAY_ICON = WM_APP + 1;
constexpr UINT_PTR TIMER_FRAME = 1;
constexpr double PI = 3.14159265358979323846;

enum {
  ID_ENTER = 1,
  ID_ADD,
  ID_SEARCH,
  ID_SEARCH_INPUT,
  ID_MENU,
  ID_CARDS,
  ID_MENU_CLOSE,
  ID_M_ADD,
  ID_M_EXPORT,
  ID_M_IMPORT,
  ID_M_THEME,
  ID_M_LANDING,
  ID_M_LANG,
  ID_M_OPTIONS,
  ID_M_RESET,
  ID_M_ABOUT,
  ID_LANG_BASE = 200,
  ID_CHIP_ALL = 300,
  ID_CHIP_BASE = 310,
  ID_TRAY_SHOW = 2001,
  ID_TRAY_ADD = 2002,
  ID_TRAY_QUIT = 2003,
};

struct V3 { float x = 0, y = 0, z = 0; };

struct ItemHit {
  float x = 0, y = 0, r = 0;
  RECT rc{};
  std::string id;
  bool circular = false;
};

struct UiZone {
  RECT rc{};
  int id = 0;
};

struct Star { float x, y, r, ph; BYTE a; };

struct AppState {
  HINSTANCE hInst = nullptr;
  HWND hwnd = nullptr;
  arke::VaultStore* store = nullptr;
  arke_win::ThemeBrushes br;
  HFONT fHuge = nullptr, fTitle = nullptr, fBody = nullptr, fBold = nullptr, fSmall = nullptr, fIcons = nullptr;
  std::unique_ptr<Gdiplus::Bitmap> logo;
  std::unordered_map<std::string, std::unique_ptr<Gdiplus::Image>> thumbCache;

  NOTIFYICONDATAW nid{};
  bool trayAdded = false;
  bool forceQuit = false;

  int page = 0; // 0 = landing, 1 = 3D constellation, 2 = cards
  double phase = 0.0;
  double lastTime = 0.0;

  // 3D camera
  float yaw = 0.45f, pitch = 0.18f, camDist = 12.5f;
  float yawVel = 0.0f;
  bool dragging = false, dragMoved = false;
  POINT dragStart{}, lastDrag{};
  bool mouseTracking = false;

  // UI state
  bool menuOpen = false, langOpen = false;
  bool searchOpen = false, searchFocus = false;
  std::wstring searchText;
  std::string filterMood = "all";
  std::vector<arke::MoodDefinition> moodList;
  int hoverId = -1;
  std::string hoverBall;
  std::vector<UiZone> zones;
  std::vector<ItemHit> itemHits;
  int scrollY = 0, maxScrollY = 0;
  RECT searchInputRc{};
  std::wstring toastMsg;
  ULONGLONG toastUntil = 0;
  std::vector<Star> stars;

  void ensureStars() {
    if (!stars.empty()) return;
    std::mt19937 rng(1337);
    std::uniform_real_distribution<float> ux(0.0f, 1.0f), uy(0.0f, 1.0f);
    for (int i = 0; i < 150; ++i) {
      Star st{};
      st.x = ux(rng); st.y = uy(rng);
      st.r = 0.6f + (i % 4) * 0.35f;
      st.ph = ux(rng) * 6.28f;
      st.a = static_cast<BYTE>(60 + (i * 29) % 120);
      stars.push_back(st);
    }
  }

  void showToast(const std::string& utf8) {
    toastMsg = arke_win::toWide(utf8);
    toastUntil = GetTickCount64() + 3200;
    InvalidateRect(hwnd, nullptr, FALSE);
  }

  void rebuildThumbCache() {
    thumbCache.clear();
    for (const auto& m : store->memories()) {
      auto p = store->resolveMediaPath(m.thumbnailPath);
      if (arke::fs::exists(p)) {
        auto img = std::make_unique<Gdiplus::Image>(p.wstring().c_str());
        if (img->GetLastStatus() == Gdiplus::Ok) thumbCache[m.id] = std::move(img);
      }
    }
  }

  std::vector<arke::Memory> filteredMemories() const {
    std::string q = arke_win::toUtf8(searchText);
    std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    std::vector<arke::Memory> out;
    for (const auto& m : store->memories()) {
      if (filterMood != "all" && m.mood != filterMood) continue;
      if (!q.empty()) {
        std::string st = arke::storyToPlain(m.story);
        std::string lc = m.location ? m.location->name : "";
        std::transform(st.begin(), st.end(), st.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::transform(lc.begin(), lc.end(), lc.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (st.find(q) == std::string::npos && lc.find(q) == std::string::npos) continue;
      }
      out.push_back(m);
    }
    return out;
  }

  bool hasFilter() const { return !searchText.empty() || filterMood != "all"; }

  void refreshTheme() {
    br.rebuild(store->activeTheme());
    moodList = store->allMoods();
    bool valid = (filterMood == "all");
    for (const auto& md : moodList) if (md.value == filterMood) valid = true;
    if (!valid) filterMood = "all";
    itemHits.clear();
    zones.clear();
    InvalidateRect(hwnd, nullptr, TRUE);
  }
};

// ---------------------------------------------------------------- helpers

inline Gdiplus::Color colWithA(Gdiplus::Color c, int a) {
  return Gdiplus::Color(static_cast<BYTE>(std::clamp(a, 0, 255)), c.GetR(), c.GetG(), c.GetB());
}

inline Gdiplus::Color blendGp(Gdiplus::Color a, Gdiplus::Color b, float t) {
  auto mix = [t](int x, int y) { return static_cast<BYTE>(std::clamp(x + (y - x) * t, 0.0f, 255.0f)); };
  return Gdiplus::Color(255, mix(a.GetR(), b.GetR()), mix(a.GetG(), b.GetG()), mix(a.GetB(), b.GetB()));
}

inline void addRoundRect(Gdiplus::GraphicsPath& p, float x, float y, float w, float h, float r) {
  if (w <= 0 || h <= 0) return;
  r = std::min(r, std::min(w, h) * 0.5f);
  if (r < 0.8f) { p.AddRectangle(Gdiplus::RectF(x, y, w, h)); return; }
  float d = r * 2.0f;
  p.AddArc(x, y, d, d, 180, 90);
  p.AddArc(x + w - d, y, d, d, 270, 90);
  p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
  p.AddArc(x, y + h - d, d, d, 90, 90);
  p.CloseFigure();
}

inline void fillRectGp(Gdiplus::Graphics& g, Gdiplus::Color c, float x, float y, float w, float h) {
  Gdiplus::SolidBrush b(c);
  g.FillRectangle(&b, x, y, w, h);
}

inline void drawLineGp(Gdiplus::Graphics& g, Gdiplus::Color c, float width, float x1, float y1, float x2, float y2) {
  Gdiplus::Pen p(c, width);
  g.DrawLine(&p, x1, y1, x2, y2);
}

inline void fillRound(Gdiplus::Graphics& g, Gdiplus::Color c, float x, float y, float w, float h, float r) {
  Gdiplus::GraphicsPath p;
  addRoundRect(p, x, y, w, h, r);
  Gdiplus::SolidBrush b(c);
  g.FillPath(&b, &p);
}

inline void strokeRound(Gdiplus::Graphics& g, Gdiplus::Color c, float width, float x, float y, float w, float h, float r) {
  Gdiplus::GraphicsPath p;
  addRoundRect(p, x, y, w, h, r);
  Gdiplus::Pen pen(c, width);
  g.DrawPath(&pen, &p);
}

inline SIZE measureText(HDC dc, HFONT f, const std::wstring& text) {
  HFONT old = static_cast<HFONT>(SelectObject(dc, f));
  SIZE sz{0, 0};
  if (!text.empty()) GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &sz);
  SelectObject(dc, old);
  return sz;
}

inline void drawTextGdi(HDC dc, HFONT f, Gdiplus::Color color, const std::wstring& text, RECT rc, UINT flags) {
  HFONT old = static_cast<HFONT>(SelectObject(dc, f));
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, RGB(color.GetR(), color.GetG(), color.GetB()));
  DrawTextW(dc, text.c_str(), -1, &rc, flags);
  SelectObject(dc, old);
}

inline std::string trS(const std::string& lang, const char* key) {
  return arke::tr(lang, key);
}

inline std::wstring trW(const std::string& lang, const char* key) {
  return arke_win::toWide(arke::tr(lang, key));
}

void addZone(AppState* s, float x, float y, float w, float h, int id) {
  UiZone z{};
  z.rc = {static_cast<LONG>(x), static_cast<LONG>(y), static_cast<LONG>(x + w), static_cast<LONG>(y + h)};
  z.id = id;
  s->zones.push_back(z);
}

void drawPill(AppState* s, Gdiplus::Graphics& g, HDC dc, float x, float y, float w, float h,
              const std::wstring& text, HFONT font, Gdiplus::Color bg, Gdiplus::Color border,
              Gdiplus::Color fg, bool hover, int zoneId) {
  if (hover) bg = colWithA(blendGp(bg, fg, 0.12f), 255);
  fillRound(g, bg, x, y, w, h, h * 0.5f);
  strokeRound(g, border, 1.0f, x, y, w, h, h * 0.5f);
  RECT rc{static_cast<LONG>(x), static_cast<LONG>(y), static_cast<LONG>(x + w), static_cast<LONG>(y + h)};
  drawTextGdi(dc, font, fg, text, rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  if (zoneId >= 0) addZone(s, x, y, w, h, zoneId);
}

void drawOrb(Gdiplus::Graphics& g, float x, float y, float r, Gdiplus::Color c, float att, bool hover) {
  if (r < 1.5f) r = 1.5f;
  att = std::clamp(att, 0.35f, 1.0f);

  float gr = r * 2.7f;
  Gdiplus::GraphicsPath gp;
  gp.AddEllipse(x - gr, y - gr, gr * 2, gr * 2);
  Gdiplus::PathGradientBrush pgb(&gp);
  pgb.SetCenterColor(Gdiplus::Color(static_cast<BYTE>(78 * att), c.GetR(), c.GetG(), c.GetB()));
  Gdiplus::Color surround(0, c.GetR(), c.GetG(), c.GetB());
  int cnt = 1;
  pgb.SetSurroundColors(&surround, &cnt);
  g.FillEllipse(&pgb, x - gr, y - gr, gr * 2, gr * 2);

  Gdiplus::GraphicsPath bp;
  bp.AddEllipse(x - r, y - r, r * 2, r * 2);
  Gdiplus::PathGradientBrush bgb(&bp);
  Gdiplus::Color white(255, 255, 255, 255);
  Gdiplus::Color black(255, 0, 0, 0);
  Gdiplus::Color hi = blendGp(c, white, 0.55f);
  Gdiplus::Color lo = blendGp(c, black, 0.62f);
  bgb.SetCenterColor(colWithA(hi, static_cast<int>(255 * att)));
  Gdiplus::Color loSur = colWithA(lo, static_cast<int>(255 * att));
  bgb.SetSurroundColors(&loSur, &cnt);
  bgb.SetCenterPoint(Gdiplus::PointF(x - r * 0.35f, y - r * 0.35f));
  g.FillPath(&bgb, &bp);

  Gdiplus::Color rimColor = colWithA(blendGp(c, white, 0.35f), static_cast<int>(110 * att));
  Gdiplus::Pen rim(rimColor, std::max(1.0f, r * 0.08f));
  g.DrawEllipse(&rim, x - r, y - r, r * 2, r * 2);

  Gdiplus::SolidBrush spec(Gdiplus::Color(static_cast<BYTE>(200 * att), 255, 255, 255));
  g.FillEllipse(&spec, x - r * 0.52f, y - r * 0.58f, r * 0.42f, r * 0.28f);

  if (hover) {
    Gdiplus::Pen hp(Gdiplus::Color(200, 255, 255, 255), 1.5f);
    g.DrawEllipse(&hp, x - r - 6, y - r - 6, r * 2 + 12, r * 2 + 12);
  }
}

// ---------------------------------------------------------------- landing

void paintLandingScene(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  auto theme = s->store->activeTheme();
  const std::string& lang = s->store->language();
  Gdiplus::Color bg(255, 0, 0, 0);
  Gdiplus::Color bg2 = arke_win::toGpColor(theme.bg2);
  fillRectGp(g, bg, 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h));
  Gdiplus::Color fg = arke_win::toGpColor(theme.fg);
  Gdiplus::Color muted = arke_win::toGpColor(theme.fgMuted);
  Gdiplus::Color accent = arke_win::toGpColor(theme.accent);
  Gdiplus::Color line = arke_win::toGpColor(theme.line);

  s->ensureStars();
  for (const auto& st : s->stars) {
    float tw = 0.5f + 0.5f * std::sin(static_cast<float>(s->phase) * 1.3f + st.ph);
    Gdiplus::SolidBrush sb(Gdiplus::Color(static_cast<BYTE>(st.a * (0.3f + 0.6f * tw)), fg.GetR(), fg.GetG(), fg.GetB()));
    float x = st.x * w, y = st.y * h;
    g.FillEllipse(&sb, x - st.r, y - st.r, st.r * 2, st.r * 2);
  }

  float cx = w * 0.5f;
  float cy = h * 0.42f;
  float baseR = std::min(w, h) * 0.27f;

  Gdiplus::GraphicsPath gp;
  gp.AddEllipse(cx - baseR * 1.5f, cy - baseR * 1.5f, baseR * 3.0f, baseR * 3.0f);
  Gdiplus::PathGradientBrush pgb(&gp);
  pgb.SetCenterColor(Gdiplus::Color(56, accent.GetR(), accent.GetG(), accent.GetB()));
  Gdiplus::Color surround(0, bg.GetR(), bg.GetG(), bg.GetB());
  int cnt = 1;
  pgb.SetSurroundColors(&surround, &cnt);
  g.FillRectangle(&pgb, 0, 0, w, h);

  for (int i = 0; i < 42; ++i) {
    double ang = i * 2.39996 + s->phase * (0.05 + (i % 5) * 0.012);
    double r = baseR * (0.28 + ((i * 37) % 100) / 88.0);
    float x = static_cast<float>(cx + std::cos(ang) * r);
    float y = static_cast<float>(cy + std::sin(ang) * r * 0.84);
    int al = static_cast<int>(40 + 38 * std::sin(s->phase * 1.4 + i));
    Gdiplus::SolidBrush b(i % 3 == 0
                              ? Gdiplus::Color(static_cast<BYTE>(al), accent.GetR(), accent.GetG(), accent.GetB())
                              : Gdiplus::Color(static_cast<BYTE>(al), muted.GetR(), muted.GetG(), muted.GetB()));
    float sz = 1.6f + (i % 3) * 0.9f;
    g.FillEllipse(&b, x - sz, y - sz, sz * 2, sz * 2);
  }

  for (int ring = 1; ring <= 3; ++ring) {
    Gdiplus::Pen rp(Gdiplus::Color(static_cast<BYTE>(130 - ring * 26), line.GetR(), line.GetG(), line.GetB()), 1.0f);
    rp.SetDashStyle(Gdiplus::DashStyleDash);
    float rr = static_cast<float>(baseR * (0.48 + ring * 0.24) + std::sin(s->phase * 1.2 + ring) * 3.0);
    g.DrawEllipse(&rp, cx - rr, cy - rr * 0.86f, rr * 2, rr * 1.72f);
  }

  s->itemHits.clear();
  const auto& all = s->store->memories();
  std::unordered_map<std::string, Gdiplus::Color> moodCols;
  for (const auto& md : s->store->allMoods()) moodCols[md.value] = arke_win::toGpColor(md.color);

  std::vector<Gdiplus::PointF> pts;
  for (size_t i = 0; i < all.size(); ++i) {
    double norm = static_cast<double>(i) / std::max<size_t>(1, all.size());
    double rr = baseR * (0.52 + (i % 3) * 0.22);
    double spd = (i % 2 == 0 ? 1.0 : -0.7) * 0.16;
    double ang = norm * 6.283185 + s->phase * spd;
    pts.emplace_back(static_cast<float>(cx + std::cos(ang) * rr),
                     static_cast<float>(cy + std::sin(ang) * rr * 0.86));
  }
  for (size_t i = 0; i < pts.size(); ++i) {
    Gdiplus::Color mc = moodCols.count(all[i].mood) ? moodCols[all[i].mood] : accent;
    bool hover = (s->hoverBall == all[i].id);
    drawOrb(g, pts[i].X, pts[i].Y, hover ? 7.5f : 6.0f, mc, 1.0f, hover);
    ItemHit hit{};
    hit.x = pts[i].X; hit.y = pts[i].Y; hit.r = 13.0f; hit.id = all[i].id; hit.circular = true;
    hit.rc = {static_cast<LONG>(pts[i].X - 14), static_cast<LONG>(pts[i].Y - 14),
              static_cast<LONG>(pts[i].X + 14), static_cast<LONG>(pts[i].Y + 14)};
    s->itemHits.push_back(hit);
  }

  float centerR = static_cast<float>(40.0 + 2.0 * std::sin(s->phase * 2.0));
  Gdiplus::SolidBrush coreBg(bg2);
  Gdiplus::Pen corePen(Gdiplus::Color(150, accent.GetR(), accent.GetG(), accent.GetB()), 1.5f);
  g.FillEllipse(&coreBg, cx - centerR, cy - centerR, centerR * 2, centerR * 2);
  g.DrawEllipse(&corePen, cx - centerR, cy - centerR, centerR * 2, centerR * 2);
  if (s->logo) {
    g.DrawImage(s->logo.get(), cx - 22.0f, cy - 22.0f, 44.0f, 44.0f);
  }

  RECT tr{24, static_cast<LONG>(h * 0.62), w - 24, static_cast<LONG>(h * 0.62) + 56};
  drawTextGdi(memDc, s->fHuge, fg, trW(lang, "landing.title"), tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  std::string hint = all.empty()
                         ? trS(lang, "landing.noMemories")
                         : (std::to_string(all.size()) + " " +
                            trS(lang, all.size() == 1 ? "common.memory_one" : "common.memory_other") +
                            " \xC2\xB7 " + trS(lang, "landing.hint"));
  RECT hr{24, static_cast<LONG>(h * 0.62) + 62, w - 24, static_cast<LONG>(h * 0.62) + 90};
  drawTextGdi(memDc, s->fBody, muted, arke_win::toWide(hint), hr, DT_CENTER | DT_SINGLELINE);

  // ENTER pill
  std::wstring enterLabel = trW(lang, "landing.button");
  SIZE esz = measureText(memDc, s->fBody, enterLabel);
  float ew = static_cast<float>(std::max<LONG>(210, esz.cx + 64));
  float ex = cx - ew * 0.5f;
  float ey = static_cast<float>(h) - 92.0f;
  bool hoverEnter = (s->hoverId == ID_ENTER);
  drawPill(s, g, memDc, ex, ey, ew, 44.0f, enterLabel, s->fBody,
           Gdiplus::Color(235, bg2.GetR(), bg2.GetG(), bg2.GetB()),
           colWithA(hoverEnter ? accent : line, 220),
           hoverEnter ? accent : fg, false, ID_ENTER);
}

// ---------------------------------------------------------------- constellation

void paintConstellation(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  auto theme = s->store->activeTheme();
  const std::string& lang = s->store->language();
  Gdiplus::Color bg(255, 0, 0, 0);
  fillRectGp(g, bg, 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h));
  Gdiplus::Color fg = arke_win::toGpColor(theme.fg);
  Gdiplus::Color muted = arke_win::toGpColor(theme.fgMuted);
  Gdiplus::Color accent = arke_win::toGpColor(theme.accent);

  s->ensureStars();
  for (const auto& st : s->stars) {
    float tw = 0.5f + 0.5f * std::sin(static_cast<float>(s->phase) * 1.3f + st.ph);
    Gdiplus::SolidBrush sb(Gdiplus::Color(static_cast<BYTE>(st.a * 0.45f * (0.35f + 0.65f * tw)), fg.GetR(), fg.GetG(), fg.GetB()));
    float x = st.x * w, y = st.y * h;
    g.FillEllipse(&sb, x - st.r * 0.7f, y - st.r * 0.7f, st.r * 1.4f, st.r * 1.4f);
  }

  auto list = s->filteredMemories();
  s->itemHits.clear();

  if (list.empty()) {
    std::wstring emptyMsg = s->store->memories().empty() ? trW(lang, "timeline.noMemories") : trW(lang, "common.noMatches");
    RECT r{20, static_cast<LONG>(h * 0.5 - 44), static_cast<LONG>(w - 20), static_cast<LONG>(h * 0.5 - 12)};
    drawTextGdi(memDc, s->fTitle, muted, emptyMsg, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (s->store->memories().empty()) {
      std::wstring addLabel = L"+ " + trW(lang, "common.addMemory");
      SIZE asz = measureText(memDc, s->fBody, addLabel);
      float aw = static_cast<float>(asz.cx + 56);
      float ax = w * 0.5f - aw * 0.5f;
      bool hv = (s->hoverId == ID_ADD);
      drawPill(s, g, memDc, ax, static_cast<float>(h * 0.5 + 8), aw, 40.0f, addLabel, s->fBody,
               Gdiplus::Color(230, arke_win::toGpColor(theme.bg2).GetR(), arke_win::toGpColor(theme.bg2).GetG(), arke_win::toGpColor(theme.bg2).GetB()),
               colWithA(hv ? accent : arke_win::toGpColor(theme.line), 220), fg, false, ID_ADD);
    } else {
      RECT r2{20, static_cast<LONG>(h * 0.5), static_cast<LONG>(w - 20), static_cast<LONG>(h * 0.5 + 26)};
      drawTextGdi(memDc, s->fBody, colWithA(muted, 160), trW(lang, "constellation.tryDifferentWords"), r2, DT_CENTER | DT_SINGLELINE);
    }
    return;
  }

  // camera
  float focal = (h * 0.5f) / std::tan(30.0f * static_cast<float>(PI) / 180.0f);
  float cx = w * 0.5f;
  float cy = h * 0.5f + 6.0f;
  float cy_ = std::cos(s->yaw), sy_ = std::sin(s->yaw);
  float cp = std::cos(s->pitch), sp = std::sin(s->pitch);
  auto project = [&](const V3& p, float& ox, float& oy, float& depth) -> bool {
    float x1 = p.x * cy_ + p.z * sy_;
    float z1 = -p.x * sy_ + p.z * cy_;
    float y2 = p.y * cp - z1 * sp;
    float z2 = p.y * sp + z1 * cp;
    depth = s->camDist - z2;
    if (depth < 0.7f) return false;
    float f = focal / depth;
    ox = cx + x1 * f;
    oy = cy - y2 * f;
    return true;
  };

  size_t n = list.size();
  std::vector<V3> pos(n);
  for (size_t i = 0; i < n; ++i) {
    double phi = std::acos(-1.0 + (2.0 * static_cast<double>(i)) / static_cast<double>(std::max<size_t>(n, 1)));
    double theta = std::sqrt(static_cast<double>(n) * PI) * phi;
    double r = 5.0 + (i % 3);
    double seed = static_cast<double>(static_cast<unsigned char>(list[i].id.empty() ? 0 : list[i].id[0]));
    double bob = std::sin(s->phase * 0.55 + seed) * 0.12;
    pos[i] = {static_cast<float>(r * std::sin(phi) * std::cos(theta)),
              static_cast<float>(r * std::sin(phi) * std::sin(theta) + bob),
              static_cast<float>(r * std::cos(phi))};
  }

  std::unordered_map<std::string, arke::MoodDefinition> moodMap;
  for (const auto& md : s->store->allMoods()) moodMap[md.value] = md;
  auto moodColor = [&](const std::string& mv) -> Gdiplus::Color {
    auto it = moodMap.find(mv);
    if (it != moodMap.end()) return arke_win::toGpColor(it->second.color);
    return accent;
  };

  // base lines between consecutive memories
  for (size_t i = 0; i + 1 < n; ++i) {
    float ax, ay, ad, bx, by, bd;
    if (!project(pos[i], ax, ay, ad) || !project(pos[i + 1], bx, by, bd)) continue;
    float att = std::clamp(1.3f - (ad - (s->camDist - 8.0f)) / 26.0f, 0.2f, 1.0f);
    Gdiplus::Pen p(Gdiplus::Color(static_cast<BYTE>(48 * att), 255, 255, 255), 1.0f);
    g.DrawLine(&p, ax, ay, bx, by);
  }

  // same-mood curved connections
  std::unordered_map<std::string, std::vector<size_t>> groups;
  for (size_t i = 0; i < n; ++i) groups[list[i].mood].push_back(i);
  for (const auto& kv : groups) {
    const auto& idxs = kv.second;
    if (idxs.size() < 2) continue;
    Gdiplus::Color mc = moodColor(kv.first);
    for (size_t k = 0; k + 1 < idxs.size(); ++k) {
      V3 p1 = pos[idxs[k]], p2 = pos[idxs[k + 1]];
      V3 mid{(p1.x + p2.x) * 0.5f, (p1.y + p2.y) * 0.5f + 0.8f, (p1.z + p2.z) * 0.5f};
      float dx = p2.x - p1.x, dz = p2.z - p1.z;
      float xz = std::sqrt(dx * dx + dz * dz);
      if (xz > 0.0001f) {
        mid.x += (-dz / xz) * 0.5f;
        mid.z += (dx / xz) * 0.5f;
      }
      std::vector<Gdiplus::PointF> pts;
      for (int st = 0; st <= 28; ++st) {
        float t = st / 28.0f;
        float it = 1.0f - t;
        V3 pt{it * it * p1.x + 2 * it * t * mid.x + t * t * p2.x,
              it * it * p1.y + 2 * it * t * mid.y + t * t * p2.y,
              it * it * p1.z + 2 * it * t * mid.z + t * t * p2.z};
        float sx, sy, dep;
        if (!project(pt, sx, sy, dep)) { pts.clear(); break; }
        pts.emplace_back(sx, sy);
      }
      if (pts.size() < 2) continue;
      Gdiplus::Pen glow(colWithA(mc, 34), 6.0f);
      glow.SetLineJoin(Gdiplus::LineJoinRound);
      g.DrawLines(&glow, pts.data(), static_cast<INT>(pts.size()));
      Gdiplus::Pen core(colWithA(mc, 165), 2.2f);
      core.SetLineJoin(Gdiplus::LineJoinRound);
      g.DrawLines(&core, pts.data(), static_cast<INT>(pts.size()));
    }
  }

  // orbs, sorted far to near
  struct BallDraw { float x, y, r, depth, att; Gdiplus::Color color; std::string id; };
  std::vector<BallDraw> balls;
  for (size_t i = 0; i < n; ++i) {
    float sx, sy, dep;
    if (!project(pos[i], sx, sy, dep)) continue;
    float r = 0.22f * focal / dep;
    float att = std::clamp(1.3f - (dep - (s->camDist - 8.0f)) / 26.0f, 0.4f, 1.0f);
    balls.push_back({sx, sy, r, dep, att, moodColor(list[i].mood), list[i].id});
  }
  std::sort(balls.begin(), balls.end(), [](const BallDraw& a, const BallDraw& b) { return a.depth > b.depth; });

  for (const auto& b : balls) {
    bool hover = (s->hoverBall == b.id);
    drawOrb(g, b.x, b.y, b.r * (hover ? 1.15f : 1.0f), b.color, b.att, hover);
    ItemHit hit{};
    hit.x = b.x; hit.y = b.y; hit.r = b.r + 6.0f; hit.id = b.id; hit.circular = true;
    hit.rc = {static_cast<LONG>(b.x - hit.r), static_cast<LONG>(b.y - hit.r),
              static_cast<LONG>(b.x + hit.r), static_cast<LONG>(b.y + hit.r)};
    s->itemHits.push_back(hit);
  }

  // hover label
  if (!s->hoverBall.empty()) {
    for (const auto& h2 : s->itemHits) {
      if (h2.id != s->hoverBall) continue;
      for (const auto& m : list) {
        if (m.id != h2.id) continue;
        std::wstring snippet = arke_win::toWide(arke::storyToPlain(m.story).substr(0, 34));
        if (snippet.empty()) snippet = trW(lang, "common.memory_one");
        SIZE tsz = measureText(memDc, s->fSmall, snippet);
        float lw = static_cast<float>(std::min<int>(tsz.cx + 26, 320));
        float lx = std::clamp(h2.x - lw * 0.5f, 12.0f, static_cast<float>(w) - lw - 12.0f);
        float ly = h2.y + h2.r + 10.0f;
        if (ly + 30 > h - 12) ly = h2.y - h2.r - 38.0f;
        Gdiplus::Color b2 = arke_win::toGpColor(theme.bg2);
        fillRound(g, Gdiplus::Color(230, b2.GetR(), b2.GetG(), b2.GetB()), lx, ly, lw, 28.0f, 8.0f);
        strokeRound(g, colWithA(arke_win::toGpColor(theme.line), 220), 1.0f, lx, ly, lw, 28.0f, 8.0f);
        RECT lr{static_cast<LONG>(lx), static_cast<LONG>(ly), static_cast<LONG>(lx + lw), static_cast<LONG>(ly + 28)};
        drawTextGdi(memDc, s->fSmall, fg, snippet, lr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        break;
      }
      break;
    }
  }
}

// ---------------------------------------------------------------- cards

void paintCardsView(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  auto list = s->filteredMemories();
  const std::string& lang = s->store->language();
  auto theme = s->store->activeTheme();
  s->itemHits.clear();

  if (list.empty()) {
    s->maxScrollY = 0;
    RECT r{24, 120, w - 24, h - 40};
    std::string msg = s->store->memories().empty() ? trS(lang, "mobile.noMemories") : trS(lang, "common.noMatches");
    drawTextGdi(memDc, s->fBody, arke_win::toGpColor(theme.fgMuted), arke_win::toWide(msg), r, DT_CENTER | DT_SINGLELINE);
    return;
  }

  int margin = 18, gap = 14;
  int top = 68;
  int cols = std::max(1, (w - margin * 2 + gap) / 280);
  int cardW = (w - margin * 2 - gap * (cols - 1)) / cols;
  int cardH = 264;
  int rows = (static_cast<int>(list.size()) + cols - 1) / cols;
  int totalH = rows * (cardH + gap) + top + 20;
  s->maxScrollY = std::max(0, totalH - h);
  s->scrollY = std::clamp(s->scrollY, 0, s->maxScrollY);

  Gdiplus::SolidBrush cardBr(arke_win::toGpColor(theme.bg2));
  Gdiplus::Pen linePen(arke_win::toGpColor(theme.line), 1.0f);
  std::unordered_map<std::string, arke::MoodDefinition> moodMap;
  for (const auto& md : s->store->allMoods()) moodMap[md.value] = md;

  for (size_t i = 0; i < list.size(); ++i) {
    int col = static_cast<int>(i) % cols;
    int row = static_cast<int>(i) / cols;
    int x = margin + col * (cardW + gap);
    int y = top + row * (cardH + gap) - s->scrollY;
    if (y + cardH < top - 8 || y > h) continue;

    fillRound(g, arke_win::toGpColor(theme.bg2), static_cast<float>(x), static_cast<float>(y),
              static_cast<float>(cardW), static_cast<float>(cardH), 14.0f);
    strokeRound(g, arke_win::toGpColor(theme.line), 1.0f, static_cast<float>(x), static_cast<float>(y),
                static_cast<float>(cardW), static_cast<float>(cardH), 14.0f);

    const auto& m = list[i];
    if (auto it = s->thumbCache.find(m.id); it != s->thumbCache.end() && it->second->GetWidth() > 0) {
      int iw = cardW - 20, ih = 152;
      float sx = static_cast<float>(iw) / it->second->GetWidth();
      float sy = static_cast<float>(ih) / it->second->GetHeight();
      float sc = std::min(sx, sy);
      float dw = it->second->GetWidth() * sc;
      float dh = it->second->GetHeight() * sc;
      g.DrawImage(it->second.get(), x + 10.0f + (iw - dw) * 0.5f, y + 10.0f + (ih - dh) * 0.5f, dw, dh);
    }

    RECT stRc{x + 12, y + 170, x + cardW - 12, y + 226};
    std::string plain = arke::storyToPlain(m.story);
    drawTextGdi(memDc, s->fBody, arke_win::toGpColor(theme.fg), arke_win::toWide(plain), stRc,
                DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);

    std::string badge = m.mood;
    if (auto mit = moodMap.find(m.mood); mit != moodMap.end()) badge = mit->second.emoji + " " + mit->second.label;
    std::string meta = badge + " \xC2\xB7 " + m.dateAdded.substr(0, 10);
    if (!m.replies.empty()) meta += " \xC2\xB7 " + std::to_string(m.replies.size());
    RECT mtRc{x + 12, y + 232, x + cardW - 12, y + 256};
    drawTextGdi(memDc, s->fSmall, arke_win::toGpColor(theme.fgMuted), arke_win::toWide(meta), mtRc,
                DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

    ItemHit hit{};
    hit.rc = {x, y, x + cardW, y + cardH};
    hit.x = static_cast<float>(x + cardW / 2);
    hit.y = static_cast<float>(y + cardH / 2);
    hit.id = m.id;
    hit.circular = false;
    s->itemHits.push_back(hit);
  }
}

// ---------------------------------------------------------------- chrome

void paintTopBar(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w) {
  auto theme = s->store->activeTheme();
  const std::string& lang = s->store->language();
  Gdiplus::Color bg = arke_win::toGpColor(theme.bg);
  Gdiplus::Color bg2 = arke_win::toGpColor(theme.bg2);
  Gdiplus::Color fg = arke_win::toGpColor(theme.fg);
  Gdiplus::Color muted = arke_win::toGpColor(theme.fgMuted);
  Gdiplus::Color line = arke_win::toGpColor(theme.line);
  Gdiplus::Color accent = arke_win::toGpColor(theme.accent);

  const float hdr = 48.0f;
  fillRectGp(g, Gdiplus::Color(214, bg.GetR(), bg.GetG(), bg.GetB()), 0.0f, 0.0f, static_cast<float>(w), hdr);
  drawLineGp(g, colWithA(line, 200), 1.0f, 0.0f, hdr - 0.5f, static_cast<float>(w), hdr - 0.5f);

  // centered logo + name
  Gdiplus::FontFamily ff(L"Consolas");
  Gdiplus::Font nameFont(&ff, 13.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
  Gdiplus::StringFormat fmt;
  fmt.SetAlignment(Gdiplus::StringAlignmentCenter);
  fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
  Gdiplus::RectF nameRc(0.0f, 0.0f, static_cast<float>(w), hdr);
  Gdiplus::SolidBrush fgBr(fg);
  g.DrawString(L"ARK-E", -1, &nameFont, nameRc, &fmt, &fgBr);
  if (s->logo) {
    float lx = w * 0.5f - 42.0f;
    g.DrawImage(s->logo.get(), lx, hdr * 0.5f - 9.0f, 18.0f, 18.0f);
  }

  // left pill: view switch
  bool onCards = (s->page == 2);
  std::wstring viewLabel = onCards ? L"Constellation" : L"Cards";
  SIZE vsz = measureText(memDc, s->fSmall, viewLabel);
  float vw = static_cast<float>(vsz.cx + 34);
  bool hv = (s->hoverId == ID_CARDS);
  drawPill(s, g, memDc, 14.0f, 10.0f, vw, 28.0f, viewLabel, s->fSmall,
           Gdiplus::Color(70, 255, 255, 255), colWithA(hv ? fg : line, 170), hv ? fg : muted, false, ID_CARDS);

  // right side: menu, add, search
  float rx = static_cast<float>(w) - 58.0f;
  bool hMenu = (s->hoverId == ID_MENU || s->menuOpen);
  fillRound(g, Gdiplus::Color(40, 255, 255, 255), rx, 10.0f, 32.0f, 28.0f, 8.0f);
  strokeRound(g, colWithA(hMenu ? fg : line, 180), 1.0f, rx, 10.0f, 32.0f, 28.0f, 8.0f);
  for (int i = 0; i < 3; ++i) {
    Gdiplus::Pen lp(colWithA(fg, 190), 1.3f);
    g.DrawLine(&lp, rx + 9.0f, 18.0f + i * 6.0f, rx + 23.0f, 18.0f + i * 6.0f);
  }
  addZone(s, rx, 10.0f, 32.0f, 28.0f, ID_MENU);

  std::wstring addLabel = L"+ " + trW(lang, "common.addMemory");
  SIZE asz = measureText(memDc, s->fSmall, addLabel);
  float aw = static_cast<float>(asz.cx + 34);
  float ax = rx - 10.0f - aw;
  bool hAdd = (s->hoverId == ID_ADD);
  drawPill(s, g, memDc, ax, 10.0f, aw, 28.0f, addLabel, s->fSmall,
           Gdiplus::Color(40, 255, 255, 255), colWithA(hAdd ? fg : line, 180), hAdd ? fg : arke_win::toGpColor(theme.fg), false, ID_ADD);

  std::wstring searchLabel = s->searchOpen ? trW(lang, "common.searchClose") : trW(lang, "common.searchOpen");
  if (s->hasFilter()) searchLabel += L" \x25CF";
  SIZE ssz = measureText(memDc, s->fSmall, searchLabel);
  float sw = static_cast<float>(ssz.cx + 34);
  float sx2 = ax - 10.0f - sw;
  bool hSearch = (s->hoverId == ID_SEARCH || s->searchOpen);
  drawPill(s, g, memDc, sx2, 10.0f, sw, 28.0f, searchLabel, s->fSmall,
           Gdiplus::Color(40, 255, 255, 255), colWithA(hSearch ? fg : line, 180), hSearch ? fg : muted, false, ID_SEARCH);

  // subtle drag/zoom hint at the bottom-left for constellation
  if (s->page == 1 && !s->store->memories().empty()) {
    Gdiplus::Color dim = colWithA(muted, 120);
    RECT hr{16, static_cast<LONG>(0), static_cast<LONG>(w - 16), 0};
    hr.top = 0;
    (void)dim; (void)hr; (void)accent;
  }
}

void paintSearchPanel(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  (void)h;
  auto theme = s->store->activeTheme();
  const std::string& lang = s->store->language();
  Gdiplus::Color bg = arke_win::toGpColor(theme.bg);
  Gdiplus::Color bg2 = arke_win::toGpColor(theme.bg2);
  Gdiplus::Color fg = arke_win::toGpColor(theme.fg);
  Gdiplus::Color muted = arke_win::toGpColor(theme.fgMuted);
  Gdiplus::Color line = arke_win::toGpColor(theme.line);
  Gdiplus::Color accent = arke_win::toGpColor(theme.accent);

  float pw = static_cast<float>(std::min(460, w - 32));
  float px = (w - pw) * 0.5f;
  float py = 60.0f;
  float ix = px + 16.0f, iy = py + 16.0f, iw = pw - 32.0f, ih = 38.0f;

  // chips layout first to size the panel
  struct Chip { std::wstring label; int id; Gdiplus::Color dot; bool hasDot; };
  std::vector<Chip> chips;
  chips.push_back({trW(lang, "constellation.all"), ID_CHIP_ALL, fg, false});
  s->moodList = s->store->allMoods();
  for (size_t i = 0; i < s->moodList.size(); ++i) {
    const auto& md = s->moodList[i];
    std::wstring lbl = md.isCustom ? (arke_win::toWide(md.emoji) + L" " + arke_win::toWide(md.label))
                                   : arke_win::toWide(md.label);
    chips.push_back({lbl, ID_CHIP_BASE + static_cast<int>(i), arke_win::toGpColor(md.color), !md.isCustom});
  }
  struct ChipBox { float x, y, w, h; int id; };
  std::vector<ChipBox> boxes;
  float cx = px + 16.0f, cy = iy + ih + 14.0f;
  float maxX = px + pw - 16.0f;
  for (const auto& c : chips) {
    SIZE sz = measureText(memDc, s->fSmall, c.label);
    float cw = static_cast<float>(sz.cx + (c.hasDot ? 34 : 22));
    if (cx + cw > maxX) { cx = px + 16.0f; cy += 32.0f; }
    boxes.push_back({cx, cy, cw, 26.0f, c.id});
    cx += cw + 6.0f;
  }
  float chipsBottom = cy + 26.0f;
  float panelH = chipsBottom - py + (s->hasFilter() ? 26.0f : 12.0f);

  fillRound(g, Gdiplus::Color(242, bg.GetR(), bg.GetG(), bg.GetB()), px, py, pw, panelH, 16.0f);
  strokeRound(g, colWithA(line, 220), 1.0f, px, py, pw, panelH, 16.0f);

  // input
  bool focused = s->searchFocus;
  fillRound(g, Gdiplus::Color(22, 255, 255, 255), ix, iy, iw, ih, 12.0f);
  strokeRound(g, focused ? colWithA(accent, 180) : colWithA(line, 200), 1.0f, ix, iy, iw, ih, 12.0f);
  s->searchInputRc = {static_cast<LONG>(ix), static_cast<LONG>(iy), static_cast<LONG>(ix + iw), static_cast<LONG>(iy + ih)};
  addZone(s, ix, iy, iw, ih, ID_SEARCH_INPUT);
  RECT trc{static_cast<LONG>(ix + 14), static_cast<LONG>(iy), static_cast<LONG>(ix + iw - 12), static_cast<LONG>(iy + ih)};
  if (s->searchText.empty()) {
    drawTextGdi(memDc, s->fBody, colWithA(muted, 130), trW(lang, "common.search"), trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  } else {
    drawTextGdi(memDc, s->fBody, fg, s->searchText, trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  }
  if (focused && (static_cast<int>(GetTickCount64() / 530) % 2 == 0)) {
    SIZE tsz = measureText(memDc, s->fBody, s->searchText);
    float caretX = ix + 14.0f + static_cast<float>(tsz.cx) + 2.0f;
    Gdiplus::Pen caret(colWithA(fg, 220), 1.4f);
    g.DrawLine(&caret, caretX, iy + 9.0f, caretX, iy + ih - 9.0f);
  }

  // chips
  int chipIndex = 0;
  for (const auto& c : chips) {
    const auto& box = boxes[chipIndex];
    bool active = (c.id == ID_CHIP_ALL) ? (s->filterMood == "all")
                                        : (s->filterMood == s->moodList[static_cast<size_t>(c.id - ID_CHIP_BASE)].value);
    bool hover = (s->hoverId == c.id);
    Gdiplus::Color fill = active ? Gdiplus::Color(60, 255, 255, 255) : (hover ? Gdiplus::Color(34, 255, 255, 255) : Gdiplus::Color(18, 255, 255, 255));
    Gdiplus::Color border = active ? colWithA(fg, 150) : colWithA(line, 160);
    fillRound(g, fill, box.x, box.y, box.w, box.h, box.h * 0.5f);
    strokeRound(g, border, 1.0f, box.x, box.y, box.w, box.h, box.h * 0.5f);
    float tx = box.x + 11.0f;
    if (c.hasDot) {
      Gdiplus::SolidBrush db(c.dot);
      g.FillEllipse(&db, box.x + 10.0f, box.y + box.h * 0.5f - 3.0f, 6.0f, 6.0f);
      tx = box.x + 22.0f;
    }
    RECT crc{static_cast<LONG>(tx), static_cast<LONG>(box.y), static_cast<LONG>(box.x + box.w - 6),
             static_cast<LONG>(box.y + box.h)};
    drawTextGdi(memDc, s->fSmall, active ? fg : muted, c.label, crc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    addZone(s, box.x, box.y, box.w, box.h, c.id);
    ++chipIndex;
  }

  if (s->hasFilter()) {
    auto filtered = s->filteredMemories();
    std::wstring found = std::to_wstring(filtered.size()) + L" " +
                         trW(lang, filtered.size() == 1 ? "common.memory_one" : "common.memory_other") + L" " +
                         trW(lang, "common.found");
    RECT frc{static_cast<LONG>(px + 16), static_cast<LONG>(chipsBottom + 2), static_cast<LONG>(px + pw - 16),
             static_cast<LONG>(chipsBottom + 24)};
    drawTextGdi(memDc, s->fSmall, colWithA(muted, 180), found, frc, DT_LEFT | DT_SINGLELINE);
  }
  (void)bg2;
}

void paintDrawer(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  auto theme = s->store->activeTheme();
  const std::string& lang = s->store->language();
  Gdiplus::Color bg = arke_win::toGpColor(theme.bg);
  Gdiplus::Color bg2 = arke_win::toGpColor(theme.bg2);
  Gdiplus::Color fg = arke_win::toGpColor(theme.fg);
  Gdiplus::Color muted = arke_win::toGpColor(theme.fgMuted);
  Gdiplus::Color line = arke_win::toGpColor(theme.line);
  Gdiplus::Color danger(255, 248, 113, 113);

  // backdrop
  fillRectGp(g, Gdiplus::Color(160, 0, 0, 0), 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h));
  addZone(s, 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h), ID_MENU_CLOSE);

  float pw = static_cast<float>(std::min(304, w - 40));
  float x0 = w - pw;
  fillRectGp(g, bg, x0, 0.0f, pw, static_cast<float>(h));
  drawLineGp(g, line, 1.0f, x0, 0.0f, x0, static_cast<float>(h));

  // header
  RECT titleRc{static_cast<LONG>(x0 + 20), 14, static_cast<LONG>(x0 + pw - 60), 44};
  drawTextGdi(memDc, s->fSmall, muted, s->langOpen ? trW(lang, "app.language") : trW(lang, "app.menu"), titleRc,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  float closeX = x0 + pw - 44.0f;
  bool hClose = (s->hoverId == ID_MENU_CLOSE && false);
  (void)hClose;
  fillRound(g, Gdiplus::Color(18, 255, 255, 255), closeX, 16.0f, 28.0f, 28.0f, 14.0f);
  strokeRound(g, colWithA(line, 220), 1.0f, closeX, 16.0f, 28.0f, 28.0f, 14.0f);
  {
    Gdiplus::Pen xp(muted, 1.4f);
    g.DrawLine(&xp, closeX + 9.5f, 25.5f, closeX + 18.5f, 34.5f);
    g.DrawLine(&xp, closeX + 18.5f, 25.5f, closeX + 9.5f, 34.5f);
  }
  addZone(s, closeX, 16.0f, 28.0f, 28.0f, ID_MENU_CLOSE);
  drawLineGp(g, line, 1.0f, x0, 58.0f, x0 + pw, 58.0f);

  struct Row { int id; const wchar_t* icon; std::wstring label; bool danger; };
  std::vector<Row> rows;

  if (s->langOpen) {
    rows.push_back({ID_M_LANG, L"\xE72B", trW(lang, "common.back"), false});
    const auto& langs = arke::supportedLanguages();
    for (size_t i = 0; i < langs.size(); ++i) {
      std::wstring label = arke_win::toWide(langs[i].nativeName) + L"  (" + arke_win::toWide(langs[i].shortCode) + L")";
      rows.push_back({ID_LANG_BASE + static_cast<int>(i), L"", label, false});
    }
  } else {
    rows.push_back({ID_M_ADD, L"\xE710", trW(lang, "app.addMemory"), false});
    if (s->store->memories().size() > 0) {
      rows.push_back({ID_M_EXPORT, L"\xE896", trW(lang, "app.exportArchive"), false});
    }
    rows.push_back({ID_M_IMPORT, L"\xE898", trW(lang, "app.importArchive"), false});
    rows.push_back({ID_M_THEME, L"\xE790", trW(lang, "app.themeStudio.menuLabel"), false});
    rows.push_back({ID_M_LANDING, L"\xE72B", trW(lang, "app.backToBlackHole"), false});
    std::string code = s->store->language();
    rows.push_back({ID_M_LANG, L"\xE774", trW(lang, "app.language") + L" \u00B7 " + arke_win::toWide(code), false});
    rows.push_back({ID_M_OPTIONS, L"\xE713", trW(lang, "atlas.options"), false});
    if (s->store->memories().size() > 0) {
      rows.push_back({ID_M_RESET, L"\xE7BA", trW(lang, "app.resetArchive"), true});
    }
    rows.push_back({ID_M_ABOUT, L"\xE946", trW(lang, "app.about.menuLabel"), false});
  }

  float y = 70.0f;
  float rowH = 40.0f;
  for (const auto& r : rows) {
    if (y + rowH > h - 54.0f) break;
    bool hover = (s->hoverId == r.id);
    if (hover) fillRound(g, Gdiplus::Color(24, 255, 255, 255), x0 + 10.0f, y, pw - 20.0f, rowH - 2.0f, 10.0f);
    Gdiplus::Color tc = r.danger ? danger : fg;
    if (!r.icon[0] && r.id >= ID_LANG_BASE) {
      // language row: highlight current
      const auto& langs = arke::supportedLanguages();
      size_t idx = static_cast<size_t>(r.id - ID_LANG_BASE);
      bool current = idx < langs.size() && langs[idx].code == s->store->language();
      if (current) tc = arke_win::toGpColor(theme.accent);
    }
    RECT irc{static_cast<LONG>(x0 + 14), static_cast<LONG>(y), static_cast<LONG>(x0 + 46), static_cast<LONG>(y + rowH - 2)};
    if (r.icon[0]) drawTextGdi(memDc, s->fIcons, colWithA(tc, 200), r.icon, irc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    RECT lrc{static_cast<LONG>(x0 + 50), static_cast<LONG>(y), static_cast<LONG>(x0 + pw - 12), static_cast<LONG>(y + rowH - 2)};
    drawTextGdi(memDc, s->fBody, tc, r.label, lrc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    addZone(s, x0 + 8.0f, y, pw - 16.0f, rowH - 2.0f, r.id);
    y += rowH + 2.0f;
  }

  // footer
  float fy = static_cast<float>(h) - 46.0f;
  drawLineGp(g, line, 1.0f, x0, fy, x0 + pw, fy);
  RECT frc{static_cast<LONG>(x0 + 20), static_cast<LONG>(fy + 8), static_cast<LONG>(x0 + pw - 16), static_cast<LONG>(fy + 36)};
  drawTextGdi(memDc, s->fSmall, muted, trW(lang, "app.tagline"), frc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  (void)bg2;
}

void paintToast(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  if (s->toastMsg.empty() || GetTickCount64() >= s->toastUntil) return;
  auto theme = s->store->activeTheme();
  Gdiplus::Color bg2 = arke_win::toGpColor(theme.bg2);
  Gdiplus::Color fg = arke_win::toGpColor(theme.fg);
  SIZE sz = measureText(memDc, s->fSmall, s->toastMsg);
  float tw = static_cast<float>(std::min<int>(sz.cx + 40, w - 40));
  float tx = (w - tw) * 0.5f;
  float ty = static_cast<float>(h) - 64.0f;
  fillRound(g, Gdiplus::Color(235, bg2.GetR(), bg2.GetG(), bg2.GetB()), tx, ty, tw, 34.0f, 17.0f);
  strokeRound(g, colWithA(arke_win::toGpColor(theme.line), 220), 1.0f, tx, ty, tw, 34.0f, 17.0f);
  RECT trc{static_cast<LONG>(tx), static_cast<LONG>(ty), static_cast<LONG>(tx + tw), static_cast<LONG>(ty + 34)};
  drawTextGdi(memDc, s->fSmall, fg, s->toastMsg, trc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

// ---------------------------------------------------------------- actions

void openMemoryModal(AppState* s, const std::string& id) {
  arke_win::showMemoryDetailModal(s->hwnd, s->hInst, *s->store, id, [s]() {
    s->rebuildThumbCache();
    s->refreshTheme();
  });
  s->rebuildThumbCache();
  s->refreshTheme();
}

void handleZone(AppState* s, int id, HWND hwnd) {
  const std::string lang = s->store->language();
  if (id >= ID_LANG_BASE && id < ID_LANG_BASE + 32) {
    const auto& langs = arke::supportedLanguages();
    size_t idx = static_cast<size_t>(id - ID_LANG_BASE);
    if (idx < langs.size()) {
      s->store->setLanguage(langs[idx].code);
      s->refreshTheme();
    }
    return;
  }
  if (id >= ID_CHIP_BASE && id < ID_CHIP_BASE + 64) {
    size_t idx = static_cast<size_t>(id - ID_CHIP_BASE);
    if (idx < s->moodList.size()) {
      const std::string& mv = s->moodList[idx].value;
      s->filterMood = (s->filterMood == mv) ? "all" : mv;
    }
    s->hoverBall.clear();
    s->scrollY = 0;
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  switch (id) {
    case ID_ENTER:
      s->page = 1;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_ADD:
    case ID_M_ADD:
      s->menuOpen = false;
      s->langOpen = false;
      if (arke_win::showAddEditMemoryModal(hwnd, s->hInst, *s->store, std::nullopt)) {
        s->rebuildThumbCache();
        s->refreshTheme();
      }
      break;
    case ID_SEARCH:
      s->searchOpen = !s->searchOpen;
      if (s->searchOpen) {
        s->searchFocus = true;
      } else {
        s->searchFocus = false;
        s->searchText.clear();
        s->filterMood = "all";
        s->hoverBall.clear();
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_SEARCH_INPUT:
      s->searchFocus = true;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_MENU:
      s->menuOpen = true;
      s->langOpen = false;
      s->searchFocus = false;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_MENU_CLOSE:
      s->menuOpen = false;
      s->langOpen = false;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_CARDS:
      if (s->page == 1) s->page = 2;
      else if (s->page == 2) s->page = 1;
      s->scrollY = 0;
      s->hoverBall.clear();
      InvalidateRect(hwnd, nullptr, TRUE);
      break;
    case ID_M_EXPORT: {
      s->menuOpen = false;
      auto dst = arke_win::saveFileDialog(hwnd, L"arke-archive.arke", L"ARK-E Archive (*.arke;*.zip)\0*.arke;*.zip\0", L"arke");
      if (!dst.empty()) {
        try {
          s->store->exportArchiveZip(arke::fs::path(dst));
          s->showToast(trS(lang, "app.toasts.archiveExported"));
        } catch (const std::exception& e) {
          MessageBoxW(hwnd, arke_win::toWide(e.what()).c_str(), L"ARK-E", MB_ICONERROR);
        }
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    }
    case ID_M_IMPORT: {
      s->menuOpen = false;
      auto src = arke_win::openZipDialog(hwnd);
      if (!src.empty()) {
        try {
          s->store->importArchiveZip(arke::fs::path(src));
          s->rebuildThumbCache();
          s->refreshTheme();
          s->showToast(trS(lang, "app.toasts.archiveImported"));
        } catch (const std::exception& e) {
          MessageBoxW(hwnd, arke_win::toWide(e.what()).c_str(), L"ARK-E", MB_ICONERROR);
        }
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    }
    case ID_M_THEME:
      s->menuOpen = false;
      arke_win::showThemeStudioModal(hwnd, s->hInst, *s->store, [s]() { s->refreshTheme(); });
      s->refreshTheme();
      break;
    case ID_M_LANDING:
      s->menuOpen = false;
      s->langOpen = false;
      s->page = 0;
      s->scrollY = 0;
      InvalidateRect(hwnd, nullptr, TRUE);
      break;
    case ID_M_LANG:
      s->langOpen = !s->langOpen;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_M_OPTIONS:
      s->menuOpen = false;
      arke_win::showSettingsModal(hwnd, s->hInst, *s->store, [s]() {
        s->rebuildThumbCache();
        s->refreshTheme();
      });
      break;
    case ID_M_RESET:
      s->menuOpen = false;
      if (MessageBoxW(hwnd, trW(lang, "app.confirmResetArchive").c_str(), L"ARK-E", MB_YESNO | MB_ICONWARNING) == IDYES) {
        s->store->resetArchive();
        s->rebuildThumbCache();
        s->refreshTheme();
      }
      break;
    case ID_M_ABOUT:
      s->menuOpen = false;
      arke_win::showAboutModal(hwnd, s->hInst, s->store->language(), s->store->activeTheme());
      break;
    case ID_TRAY_ADD:
      ShowWindow(hwnd, SW_SHOW);
      SetForegroundWindow(hwnd);
      if (arke_win::showAddEditMemoryModal(hwnd, s->hInst, *s->store, std::nullopt)) {
        s->rebuildThumbCache();
        s->refreshTheme();
      }
      break;
    default:
      break;
  }
}

// ---------------------------------------------------------------- window proc

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  auto* s = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_CREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
      s = reinterpret_cast<AppState*>(cs->lpCreateParams);
      s->hwnd = hwnd;
      SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(s));

      s->fHuge = arke_win::createUiFont(32, true);
      s->fTitle = arke_win::createUiFont(16, true);
      s->fBody = arke_win::createUiFont(10, false);
      s->fBold = arke_win::createUiFont(10, true);
      s->fSmall = arke_win::createUiFont(9, false);
      s->fIcons = CreateFontW(-MulDiv(11, 96, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                              DEFAULT_PITCH, L"Segoe MDL2 Assets");
      s->logo = arke_win::loadPngResource(s->hInst, IDR_LOGO_MARK);

      s->nid.cbSize = sizeof(NOTIFYICONDATAW);
      s->nid.hWnd = hwnd;
      s->nid.uID = 1;
      s->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
      s->nid.uCallbackMessage = WM_TRAY_ICON;
      s->nid.hIcon = LoadIconW(s->hInst, MAKEINTRESOURCEW(IDI_ARKE_ICON));
      wcsncpy(s->nid.szTip, L"ARK-E \u00B7 Personal Memory Archive", 127);
      s->trayAdded = Shell_NotifyIconW(NIM_ADD, &s->nid) != FALSE;

      s->lastTime = static_cast<double>(GetTickCount64()) / 1000.0;
      s->rebuildThumbCache();
      s->refreshTheme();
      SetTimer(hwnd, TIMER_FRAME, 16, nullptr);
      return 0;
    }
    case WM_GETMINMAXINFO: {
      auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
      mmi->ptMinTrackSize.x = 900;
      mmi->ptMinTrackSize.y = 600;
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_SIZE:
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    case WM_TIMER: {
      if (!s || wp != TIMER_FRAME) return 0;
      double now = static_cast<double>(GetTickCount64()) / 1000.0;
      double dt = std::clamp(now - s->lastTime, 0.0, 0.1);
      s->lastTime = now;
      bool anim = (s->page == 0 || s->page == 1);
      if (anim) {
        s->phase += dt;
        if (!s->dragging) {
          s->yawVel *= 0.94f;
          s->yaw += (0.045f + s->yawVel) * static_cast<float>(dt);
        }
      }
      bool toast = (!s->toastMsg.empty() && GetTickCount64() < s->toastUntil);
      if (s->toastMsg.size() && !toast) s->toastMsg.clear();
      if (IsWindowVisible(hwnd) && (anim || toast || s->searchOpen)) {
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    }
    case WM_PAINT: {
      if (!s) break;
      PAINTSTRUCT ps;
      HDC hdc = BeginPaint(hwnd, &ps);
      RECT cr;
      GetClientRect(hwnd, &cr);
      int w = std::max<int>(1, cr.right - cr.left);
      int h = std::max<int>(1, cr.bottom - cr.top);

      HDC memDc = CreateCompatibleDC(hdc);
      HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
      HBITMAP oldBmp = static_cast<HBITMAP>(SelectObject(memDc, memBmp));
      FillRect(memDc, &cr, s->br.bg);

      s->zones.clear();
      {
        Gdiplus::Graphics g(memDc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

        if (s->page == 0) {
          paintLandingScene(g, memDc, s, w, h);
          // landing menu button (top-right)
          float rx = static_cast<float>(w) - 54.0f;
          bool hMenu = (s->hoverId == ID_MENU || s->menuOpen);
          fillRound(g, Gdiplus::Color(40, 0, 0, 0), rx, 14.0f, 34.0f, 34.0f, 10.0f);
          strokeRound(g, Gdiplus::Color(hMenu ? 150 : 70, 255, 255, 255), 1.0f, rx, 14.0f, 34.0f, 34.0f, 10.0f);
          for (int i = 0; i < 3; ++i) {
            Gdiplus::Pen lp(Gdiplus::Color(150, 255, 255, 255), 1.3f);
            g.DrawLine(&lp, rx + 10.0f, 23.0f + i * 6.0f, rx + 24.0f, 23.0f + i * 6.0f);
          }
          addZone(s, rx, 14.0f, 34.0f, 34.0f, ID_MENU);
        } else {
          if (s->page == 1) paintConstellation(g, memDc, s, w, h);
          else paintCardsView(g, memDc, s, w, h);
          paintTopBar(g, memDc, s, w);
          if (s->searchOpen && s->page == 1) paintSearchPanel(g, memDc, s, w, h);
        }

        if (s->menuOpen) paintDrawer(g, memDc, s, w, h);
        paintToast(g, memDc, s, w, h);
      }

      BitBlt(hdc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
      SelectObject(memDc, oldBmp);
      DeleteObject(memBmp);
      DeleteDC(memDc);
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_SETCURSOR:
      if (LOWORD(lp) == HTCLIENT && s) {
        if (s->dragging) SetCursor(LoadCursorW(nullptr, IDC_SIZEALL));
        else if (s->hoverId >= 0 || !s->hoverBall.empty()) SetCursor(LoadCursorW(nullptr, IDC_HAND));
        else SetCursor(LoadCursorW(nullptr, IDC_ARROW));
        return TRUE;
      }
      break;
    case WM_MOUSEMOVE: {
      if (!s) return 0;
      POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      if (!s->mouseTracking) {
        TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
        TrackMouseEvent(&tme);
        s->mouseTracking = true;
      }
      if (s->dragging) {
        int dx = pt.x - s->lastDrag.x;
        int dy = pt.y - s->lastDrag.y;
        s->lastDrag = pt;
        if (std::abs(pt.x - s->dragStart.x) + std::abs(pt.y - s->dragStart.y) > 4) s->dragMoved = true;
        if (s->dragMoved) {
          s->yaw += dx * 0.008f;
          s->pitch = std::clamp(s->pitch + dy * 0.006f, -1.35f, 1.35f);
          s->yawVel = dx * 0.35f;
          InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
      }
      int newHover = -1;
      for (auto it = s->zones.rbegin(); it != s->zones.rend(); ++it) {
        if (PtInRect(&it->rc, pt)) { newHover = it->id; break; }
      }
      std::string newBall;
      if (newHover < 0 && !s->menuOpen && s->page != 1 && s->page != 0) {}
      if (newHover < 0 && !s->menuOpen) {
        float best = 1e9f;
        for (const auto& ih : s->itemHits) {
          if (ih.circular) {
            float ddx = pt.x - ih.x, ddy = pt.y - ih.y;
            float d2 = ddx * ddx + ddy * ddy;
            if (d2 <= ih.r * ih.r && d2 < best) {
              best = d2;
              newBall = ih.id;
            }
          } else if (PtInRect(&ih.rc, pt) && s->page == 2) {
            newBall = ih.id;
            break;
          }
        }
      }
      if (s->page == 1 && !s->dragging) {
        bool changed = (newHover != s->hoverId) || (newBall != s->hoverBall);
        s->hoverId = newHover;
        s->hoverBall = newBall;
        if (changed) InvalidateRect(hwnd, nullptr, FALSE);
      } else {
        bool changed = (newHover != s->hoverId) || (newBall != s->hoverBall);
        s->hoverId = newHover;
        s->hoverBall = (s->page == 2) ? newBall : std::string();
        if (changed) InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    }
    case WM_MOUSELEAVE:
      if (s) {
        s->mouseTracking = false;
        s->hoverId = -1;
        s->hoverBall.clear();
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_LBUTTONDOWN: {
      if (!s) return 0;
      POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      SetFocus(hwnd);
      if (s->searchOpen && s->searchFocus && !PtInRect(&s->searchInputRc, pt)) {
        // keep focus if a chip/panel element was clicked
      }
      for (auto it = s->zones.rbegin(); it != s->zones.rend(); ++it) {
        if (PtInRect(&it->rc, pt)) {
          handleZone(s, it->id, hwnd);
          return 0;
        }
      }
      if (s->menuOpen) return 0;
      if (s->page == 1) {
        s->dragging = true;
        s->dragMoved = false;
        s->dragStart = pt;
        s->lastDrag = pt;
        s->yawVel = 0.0f;
        SetCapture(hwnd);
        return 0;
      }
      if (s->page == 2 || s->page == 0) {
        float best = 1e9f;
        std::string pick;
        for (const auto& ih : s->itemHits) {
          if (s->page == 0) {
            float ddx = pt.x - ih.x, ddy = pt.y - ih.y;
            float d2 = ddx * ddx + ddy * ddy;
            if (d2 <= ih.r * ih.r && d2 < best) { best = d2; pick = ih.id; }
          } else if (PtInRect(&ih.rc, pt)) {
            pick = ih.id;
            break;
          }
        }
        if (!pick.empty()) openMemoryModal(s, pick);
      }
      return 0;
    }
    case WM_LBUTTONUP: {
      if (!s) return 0;
      if (s->dragging) {
        POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        s->dragging = false;
        ReleaseCapture();
        if (!s->dragMoved) {
          float best = 1e9f;
          std::string pick;
          for (const auto& ih : s->itemHits) {
            if (!ih.circular) continue;
            float ddx = pt.x - ih.x, ddy = pt.y - ih.y;
            float d2 = ddx * ddx + ddy * ddy;
            if (d2 <= ih.r * ih.r && d2 < best) { best = d2; pick = ih.id; }
          }
          if (!pick.empty()) openMemoryModal(s, pick);
        }
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    }
    case WM_MOUSEWHEEL: {
      if (!s) return 0;
      int delta = GET_WHEEL_DELTA_WPARAM(wp);
      POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
      ScreenToClient(hwnd, &pt);
      if (s->page == 1 && !s->menuOpen) {
        if (s->searchOpen && PtInRect(&s->searchInputRc, pt)) break;
        s->camDist = std::clamp(s->camDist - (delta / 120.0f) * 1.1f, 4.5f, 28.0f);
        InvalidateRect(hwnd, nullptr, FALSE);
      } else if (s->page == 2) {
        s->scrollY = std::clamp(s->scrollY - delta / 2, 0, s->maxScrollY);
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    }
    case WM_RBUTTONUP:
      if (s && (s->searchOpen || s->menuOpen)) {
        if (s->menuOpen) { s->menuOpen = false; s->langOpen = false; }
        else { s->searchOpen = false; s->searchFocus = false; }
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_CHAR: {
      if (!s) return 0;
      if (s->page == 1 && s->searchOpen && s->searchFocus) {
        wchar_t ch = static_cast<wchar_t>(wp);
        if (ch == L'\b') {
          if (!s->searchText.empty()) s->searchText.pop_back();
        } else if (ch >= 32 && ch != 127) {
          if (s->searchText.size() < 80) s->searchText.push_back(ch);
        } else {
          return 0;
        }
        s->hoverBall.clear();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      return 0;
    }
    case WM_KEYDOWN: {
      if (!s) return 0;
      if (wp == VK_ESCAPE) {
        if (s->menuOpen) { s->menuOpen = false; s->langOpen = false; InvalidateRect(hwnd, nullptr, FALSE); }
        else if (s->searchOpen) {
          s->searchOpen = false; s->searchFocus = false; s->searchText.clear(); s->filterMood = "all";
          InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
      }
      if (wp == VK_BACK && s->page == 1 && s->searchOpen && s->searchFocus) {
        if (!s->searchText.empty()) s->searchText.pop_back();
        s->hoverBall.clear();
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      if ((wp == 'F' || wp == 'f') && s->page == 1 && !(s->searchOpen && s->searchFocus) && !s->menuOpen) {
        s->searchOpen = !s->searchOpen;
        if (s->searchOpen) s->searchFocus = true;
        else { s->searchText.clear(); s->filterMood = "all"; s->searchFocus = false; }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
      }
      return 0;
    }
    case WM_TRAY_ICON:
      if (s) {
        if (lp == WM_LBUTTONDBLCLK) {
          ShowWindow(hwnd, SW_SHOW);
          SetForegroundWindow(hwnd);
        } else if (lp == WM_RBUTTONUP) {
          POINT pt{};
          GetCursorPos(&pt);
          HMENU menu = CreatePopupMenu();
          AppendMenuW(menu, MF_STRING, ID_TRAY_SHOW, L"Open ARK-E");
          AppendMenuW(menu, MF_STRING, ID_TRAY_ADD, L"+ Add Memory");
          AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
          AppendMenuW(menu, MF_STRING, ID_TRAY_QUIT, L"Quit");
          SetForegroundWindow(hwnd);
          TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
          DestroyMenu(menu);
        }
      }
      return 0;
    case WM_COMMAND: {
      if (!s) return 0;
      int id = LOWORD(wp);
      if (id == ID_TRAY_SHOW) {
        ShowWindow(hwnd, SW_SHOW);
        SetForegroundWindow(hwnd);
      } else if (id == ID_TRAY_ADD) {
        handleZone(s, ID_TRAY_ADD, hwnd);
      } else if (id == ID_TRAY_QUIT) {
        s->forceQuit = true;
        DestroyWindow(hwnd);
      }
      return 0;
    }
    case WM_CLOSE:
      if (s && !s->forceQuit && s->store->startupSettings().closeToTray && s->trayAdded) {
        ShowWindow(hwnd, SW_HIDE);
        return 0;
      }
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      KillTimer(hwnd, TIMER_FRAME);
      if (s && s->trayAdded) Shell_NotifyIconW(NIM_DELETE, &s->nid);
      if (s) {
        DeleteObject(s->fHuge);
        DeleteObject(s->fTitle);
        DeleteObject(s->fBody);
        DeleteObject(s->fBold);
        DeleteObject(s->fSmall);
        DeleteObject(s->fIcons);
      }
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
  std::wstring cmd = GetCommandLineW();
  HANDLE hMutex = nullptr;
  if (cmd.find(L"--new-instance") == std::wstring::npos) {
    hMutex = CreateMutexW(nullptr, TRUE, L"Local\\ArkEDesktopSingleton");
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
      CloseHandle(hMutex);
      return 0;
    }
  }

  Gdiplus::GdiplusStartupInput gdiInput;
  ULONG_PTR gdiToken = 0;
  Gdiplus::GdiplusStartup(&gdiToken, &gdiInput, nullptr);

  arke::VaultStore store(arke_win::getAppDataDir());
  arke_win::syncWindowsAutostart(store.startupSettings());

  WNDCLASSW wc{};
  wc.lpfnWndProc = MainWndProc;
  wc.hInstance = hInst;
  wc.lpszClassName = L"ArkEWin32Main";
  wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_ARKE_ICON));
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  RegisterClassW(&wc);

  AppState state;
  state.hInst = hInst;
  state.store = &store;

  if (cmd.find(L"--constellation") != std::wstring::npos) state.page = 1;

  HWND hwnd = CreateWindowExW(0, L"ArkEWin32Main", L"ARK-E",
                              WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1200, 780,
                              nullptr, nullptr, hInst, &state);

  bool startInTray = false;
  if (cmd.find(L"--tray") != std::wstring::npos || cmd.find(L"--minimized") != std::wstring::npos) {
    startInTray = true;
  }

  if (startInTray && state.trayAdded) {
    ShowWindow(hwnd, SW_HIDE);
  } else {
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);
  }

  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  Gdiplus::GdiplusShutdown(gdiToken);
  if (hMutex) CloseHandle(hMutex);
  return static_cast<int>(msg.wParam);
}

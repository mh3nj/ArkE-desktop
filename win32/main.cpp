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
constexpr UINT_PTR TIMER_ORBIT = 1;

enum {
  ID_BTN_LANDING = 1001,
  ID_BTN_MEMORIES = 1002,
  ID_BTN_SKY = 1003,
  ID_BTN_SHUFFLE = 1004,
  ID_BTN_ADD = 1005,
  ID_BTN_THEME = 1006,
  ID_BTN_SETTINGS = 1007,
  ID_BTN_ABOUT = 1008,
  ID_BTN_ENTER = 1009,
  ID_BTN_ADD_HERO = 1010,
  ID_ED_SEARCH = 1011,
  ID_CB_MOOD = 1012,
  ID_TRAY_SHOW = 2001,
  ID_TRAY_ADD = 2002,
  ID_TRAY_QUIT = 2003,
};

struct HitZone {
  RECT rc{};
  std::string memoryId;
};

struct AppState {
  HINSTANCE hInst = nullptr;
  HWND hwnd = nullptr;
  arke::VaultStore* store = nullptr;
  arke_win::ThemeBrushes br;
  HFONT fTitle = nullptr, fBody = nullptr, fBold = nullptr;
  std::unique_ptr<Gdiplus::Bitmap> logo;
  std::unordered_map<std::string, std::unique_ptr<Gdiplus::Image>> thumbCache;

  HWND btnLanding = nullptr, btnMemories = nullptr, btnSky = nullptr, btnShuffle = nullptr;
  HWND btnAdd = nullptr, btnTheme = nullptr, btnSettings = nullptr, btnAbout = nullptr;
  HWND btnEnter = nullptr, btnAddHero = nullptr;
  HWND edSearch = nullptr, cbMood = nullptr;

  NOTIFYICONDATAW nid{};
  bool trayAdded = false;
  bool forceQuit = false;

  int page = 0; // 0 = Landing, 1 = Cards, 2 = 2D Sky
  double phase = 0.0;
  int scrollY = 0;
  int maxScrollY = 0;
  std::vector<HitZone> hitZones;
  std::vector<arke::MoodDefinition> moodList;

  void rebuildThumbCache() {
    thumbCache.clear();
    for (const auto& m : store->memories()) {
      auto p = store->resolveMediaPath(m.thumbnailPath);
      if (arke::fs::exists(p)) {
        auto img = std::make_unique<Gdiplus::Image>(p.wstring().c_str());
        if (img->GetLastStatus() == Gdiplus::Ok) {
          thumbCache[m.id] = std::move(img);
        }
      }
    }
  }

  std::vector<arke::Memory> filteredMemories() const {
    wchar_t sb[128]{};
    GetWindowTextW(edSearch, sb, 128);
    std::string q = arke_win::toUtf8(sb);
    std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    int mSel = static_cast<int>(SendMessageW(cbMood, CB_GETCURSEL, 0, 0));
    std::string moodFilter = "all";
    if (mSel > 0 && mSel - 1 < static_cast<int>(moodList.size())) {
      moodFilter = moodList[mSel - 1].value;
    }

    std::vector<arke::Memory> out;
    for (const auto& m : store->memories()) {
      if (moodFilter != "all" && m.mood != moodFilter) continue;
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

  void refreshTranslationsAndTheme() {
    auto theme = store->activeTheme();
    const std::string& lang = store->language();
    br.rebuild(theme);

    LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (arke::isRtlLanguage(lang)) ex |= WS_EX_LAYOUTRTL;
    else ex &= ~WS_EX_LAYOUTRTL;
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, ex);

    SetWindowTextW(btnLanding, L"ARK-E");
    SetWindowTextW(btnMemories, arke_win::toWide(arke::tr(lang, "mobile.memories")).c_str());
    SetWindowTextW(btnSky, arke_win::toWide(arke::tr(lang, "common.map")).c_str());
    SetWindowTextW(btnShuffle, arke_win::toWide(arke::tr(lang, "common.shuffle")).c_str());
    SetWindowTextW(btnAdd, arke_win::toWide("+ " + arke::tr(lang, "common.addMemory")).c_str());
    SetWindowTextW(btnTheme, arke_win::toWide(arke::tr(lang, "app.themeStudio.menuLabel")).c_str());
    SetWindowTextW(btnSettings, arke_win::toWide(arke::tr(lang, "atlas.options")).c_str());
    SetWindowTextW(btnAbout, arke_win::toWide(arke::tr(lang, "app.about.menuLabel")).c_str());
    SetWindowTextW(btnEnter, arke_win::toWide(arke::tr(lang, "landing.button")).c_str());
    SetWindowTextW(btnAddHero, arke_win::toWide("+ " + arke::tr(lang, "common.addMemory")).c_str());

    // Mood filter dropdown
    int oldSel = static_cast<int>(SendMessageW(cbMood, CB_GETCURSEL, 0, 0));
    SendMessageW(cbMood, CB_RESETCONTENT, 0, 0);
    SendMessageW(cbMood, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(arke_win::toWide(arke::tr(lang, "constellation.all")).c_str()));
    moodList = store->allMoods();
    for (const auto& md : moodList) {
      SendMessageW(cbMood, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(arke_win::toWide(md.emoji + " " + md.label).c_str()));
    }
    SendMessageW(cbMood, CB_SETCURSEL, oldSel >= 0 ? oldSel : 0, 0);

    layoutControls();
    InvalidateRect(hwnd, nullptr, TRUE);
  }

  void layoutControls() {
    RECT cr{};
    GetClientRect(hwnd, &cr);
    int w = cr.right - cr.left;
    int h = cr.bottom - cr.top;

    MoveWindow(btnLanding, 14, 12, 86, 30, TRUE);
    MoveWindow(btnMemories, 108, 12, 102, 30, TRUE);
    MoveWindow(btnSky, 216, 12, 82, 30, TRUE);
    MoveWindow(btnShuffle, 304, 12, 92, 30, TRUE);

    int rx = std::max(410, w - 454);
    MoveWindow(btnAdd, rx, 12, 128, 30, TRUE);
    MoveWindow(btnTheme, rx + 134, 12, 114, 30, TRUE);
    MoveWindow(btnSettings, rx + 254, 12, 96, 30, TRUE);
    MoveWindow(btnAbout, rx + 356, 12, 84, 30, TRUE);

    bool onLanding = (page == 0);
    ShowWindow(btnEnter, onLanding ? SW_SHOW : SW_HIDE);
    ShowWindow(btnAddHero, onLanding ? SW_SHOW : SW_HIDE);
    if (onLanding) {
      int cy = std::max(300, h - 84);
      MoveWindow(btnEnter, w / 2 - 170, cy, 160, 36, TRUE);
      MoveWindow(btnAddHero, w / 2 + 10, cy, 160, 36, TRUE);
    }

    ShowWindow(edSearch, onLanding ? SW_HIDE : SW_SHOW);
    ShowWindow(cbMood, onLanding ? SW_HIDE : SW_SHOW);
    if (!onLanding) {
      MoveWindow(edSearch, 18, 62, std::max(180, w - 260), 26, TRUE);
      MoveWindow(cbMood, std::max(210, w - 230), 62, 212, 220, TRUE);
    }
  }
};

void openMemoryModal(AppState* s, const std::string& id) {
  arke_win::showMemoryDetailModal(s->hwnd, s->hInst, *s->store, id, [s]() {
    s->rebuildThumbCache();
    s->refreshTranslationsAndTheme();
  });
  s->rebuildThumbCache();
  s->refreshTranslationsAndTheme();
}

void paintLandingScene(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  auto theme = s->store->activeTheme();
  Gdiplus::Color bg = arke_win::toGpColor(theme.bg);
  Gdiplus::Color bg2 = arke_win::toGpColor(theme.bg2);
  Gdiplus::Color fg = arke_win::toGpColor(theme.fg);
  Gdiplus::Color muted = arke_win::toGpColor(theme.fgMuted);
  Gdiplus::Color accent = arke_win::toGpColor(theme.accent);
  Gdiplus::Color line = arke_win::toGpColor(theme.line);

  float cx = w * 0.5f;
  float cy = h * 0.44f;
  float baseR = std::min(w, h) * 0.28f;

  // Ambient glow
  Gdiplus::GraphicsPath gp;
  gp.AddEllipse(cx - baseR * 1.4f, cy - baseR * 1.4f, baseR * 2.8f, baseR * 2.8f);
  Gdiplus::PathGradientBrush pgb(&gp);
  pgb.SetCenterColor(Gdiplus::Color(48, accent.GetR(), accent.GetG(), accent.GetB()));
  Gdiplus::Color surround(0, bg.GetR(), bg.GetG(), bg.GetB());
  int cnt = 1;
  pgb.SetSurroundColors(&surround, &cnt);
  g.FillRectangle(&pgb, 0, 52, w, h - 52);

  // Dust motes
  for (int i = 0; i < 38; ++i) {
    double ang = i * 2.39996 + s->phase * (0.04 + (i % 5) * 0.01);
    double r = baseR * (0.28 + ((i * 37) % 100) / 90.0);
    float x = static_cast<float>(cx + std::cos(ang) * r);
    float y = static_cast<float>(cy + std::sin(ang) * r * 0.84);
    BYTE al = static_cast<BYTE>(40 + 40 * std::sin(s->phase * 1.4 + i));
    Gdiplus::SolidBrush b(i % 3 == 0 ? Gdiplus::Color(al, accent.GetR(), accent.GetG(), accent.GetB())
                                     : Gdiplus::Color(al, muted.GetR(), muted.GetG(), muted.GetB()));
    float sz = 2.0f + (i % 3) * 1.0f;
    g.FillEllipse(&b, x - sz, y - sz, sz * 2, sz * 2);
  }

  // Orbit rings
  for (int ring = 1; ring <= 3; ++ring) {
    Gdiplus::Pen rp(Gdiplus::Color(static_cast<BYTE>(140 - ring * 25), line.GetR(), line.GetG(), line.GetB()), 1.0f);
    rp.SetDashStyle(Gdiplus::DashStyleDash);
    float rr = static_cast<float>(baseR * (0.48 + ring * 0.24) + std::sin(s->phase * 1.2 + ring) * 3.0);
    g.DrawEllipse(&rp, cx - rr, cy - rr * 0.86f, rr * 2, rr * 1.72f);
  }

  // Orbiting memory nodes
  s->hitZones.clear();
  const auto& all = s->store->memories();
  std::unordered_map<std::string, Gdiplus::Color> moodCols;
  for (const auto& md : s->store->allMoods()) moodCols[md.value] = arke_win::toGpColor(md.color);

  std::vector<Gdiplus::PointF> pts;
  for (size_t i = 0; i < all.size(); ++i) {
    double norm = static_cast<double>(i) / std::max<size_t>(1, all.size());
    double rr = baseR * (0.52 + (i % 3) * 0.22);
    double spd = (i % 2 == 0 ? 1.0 : -0.7) * 0.18;
    double ang = norm * 6.283185 + s->phase * spd;
    pts.emplace_back(static_cast<float>(cx + std::cos(ang) * rr),
                     static_cast<float>(cy + std::sin(ang) * rr * 0.86));
  }

  Gdiplus::Pen arcP(Gdiplus::Color(28, fg.GetR(), fg.GetG(), fg.GetB()), 1.0f);
  for (size_t i = 0; i < all.size(); ++i) {
    for (size_t j = i + 1; j < all.size() && j < i + 6; ++j) {
      if (all[i].mood == all[j].mood) g.DrawLine(&arcP, pts[i], pts[j]);
    }
  }

  Gdiplus::Pen nodeP(fg, 1.2f);
  for (size_t i = 0; i < all.size(); ++i) {
    Gdiplus::Color mc = moodCols.count(all[i].mood) ? moodCols[all[i].mood] : accent;
    Gdiplus::SolidBrush halo(Gdiplus::Color(70, mc.GetR(), mc.GetG(), mc.GetB()));
    Gdiplus::SolidBrush dot(mc);
    g.FillEllipse(&halo, pts[i].X - 10.0f, pts[i].Y - 10.0f, 20.0f, 20.0f);
    g.FillEllipse(&dot, pts[i].X - 5.0f, pts[i].Y - 5.0f, 10.0f, 10.0f);
    g.DrawEllipse(&nodeP, pts[i].X - 5.0f, pts[i].Y - 5.0f, 10.0f, 10.0f);

    RECT hit{static_cast<LONG>(pts[i].X - 12), static_cast<LONG>(pts[i].Y - 12),
             static_cast<LONG>(pts[i].X + 12), static_cast<LONG>(pts[i].Y + 12)};
    s->hitZones.push_back({hit, all[i].id});
  }

  // Center mark
  float centerR = static_cast<float>(38.0 + 1.5 * std::sin(s->phase * 2.0));
  Gdiplus::SolidBrush coreBg(bg2);
  Gdiplus::Pen corePen(Gdiplus::Color(140, accent.GetR(), accent.GetG(), accent.GetB()), 1.5f);
  g.FillEllipse(&coreBg, cx - centerR, cy - centerR, centerR * 2, centerR * 2);
  g.DrawEllipse(&corePen, cx - centerR, cy - centerR, centerR * 2, centerR * 2);
  if (s->logo) {
    g.DrawImage(s->logo.get(), cx - 22.0f, cy - 22.0f, 44.0f, 44.0f);
  }

  // Title & subtitle
  SetBkMode(memDc, TRANSPARENT);
  HFONT oldF = static_cast<HFONT>(SelectObject(memDc, s->fTitle));
  SetTextColor(memDc, s->br.cFg);
  const std::string& lang = s->store->language();
  RECT tr{24, std::max(180, h - 156), w - 24, std::max(216, h - 120)};
  DrawTextW(memDc, arke_win::toWide(arke::tr(lang, "landing.title")).c_str(), -1, &tr, DT_CENTER | DT_SINGLELINE);

  SelectObject(memDc, s->fBody);
  SetTextColor(memDc, s->br.cMuted);
  std::string hint = all.empty()
                         ? arke::tr(lang, "landing.noMemories")
                         : (std::to_string(all.size()) + " " +
                            arke::tr(lang, all.size() == 1 ? "common.memory_one" : "common.memory_other") +
                            " · " + arke::tr(lang, "landing.hint"));
  RECT hr{24, std::max(218, h - 118), w - 24, std::max(242, h - 94)};
  DrawTextW(memDc, arke_win::toWide(hint).c_str(), -1, &hr, DT_CENTER | DT_SINGLELINE);
  SelectObject(memDc, oldF);
}

void paintCardsView(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  auto list = s->filteredMemories();
  const std::string& lang = s->store->language();
  auto theme = s->store->activeTheme();
  s->hitZones.clear();

  if (list.empty()) {
    s->maxScrollY = 0;
    SetBkMode(memDc, TRANSPARENT);
    HFONT oldF = static_cast<HFONT>(SelectObject(memDc, s->fBody));
    SetTextColor(memDc, s->br.cMuted);
    RECT r{24, 140, w - 24, h - 40};
    std::string msg = s->store->memories().empty() ? arke::tr(lang, "mobile.noMemories") : arke::tr(lang, "common.noMatches");
    DrawTextW(memDc, arke_win::toWide(msg).c_str(), -1, &r, DT_CENTER | DT_SINGLELINE);
    SelectObject(memDc, oldF);
    return;
  }

  int margin = 18;
  int gap = 14;
  int cols = std::max(1, (w - margin * 2 + gap) / 280);
  int cardW = (w - margin * 2 - gap * (cols - 1)) / cols;
  int cardH = 264;
  int rows = (static_cast<int>(list.size()) + cols - 1) / cols;
  int totalH = rows * (cardH + gap) + 120;
  s->maxScrollY = std::max(0, totalH - h);
  s->scrollY = std::clamp(s->scrollY, 0, s->maxScrollY);

  Gdiplus::SolidBrush cardBr(arke_win::toGpColor(theme.bg2));
  Gdiplus::Pen linePen(arke_win::toGpColor(theme.line), 1.0f);

  std::unordered_map<std::string, arke::MoodDefinition> moodMap;
  for (const auto& md : s->store->allMoods()) moodMap[md.value] = md;

  SetBkMode(memDc, TRANSPARENT);
  HFONT oldF = static_cast<HFONT>(SelectObject(memDc, s->fBody));

  for (size_t i = 0; i < list.size(); ++i) {
    int col = static_cast<int>(i) % cols;
    int row = static_cast<int>(i) / cols;
    int x = margin + col * (cardW + gap);
    int y = 104 + row * (cardH + gap) - s->scrollY;
    if (y + cardH < 96 || y > h) continue;

    g.FillRectangle(&cardBr, x, y, cardW, cardH);
    g.DrawRectangle(&linePen, x, y, cardW, cardH);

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

    SelectObject(memDc, s->fBody);
    SetTextColor(memDc, s->br.cFg);
    RECT stRc{x + 12, y + 170, x + cardW - 12, y + 226};
    std::string plain = arke::storyToPlain(m.story);
    DrawTextW(memDc, arke_win::toWide(plain).c_str(), -1, &stRc, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);

    std::string badge = m.mood;
    if (auto mit = moodMap.find(m.mood); mit != moodMap.end()) badge = mit->second.emoji + " " + mit->second.label;
    std::string meta = badge + " · " + m.dateAdded.substr(0, 10);
    if (!m.replies.empty()) meta += " · " + std::to_string(m.replies.size());
    SetTextColor(memDc, s->br.cMuted);
    RECT mtRc{x + 12, y + 232, x + cardW - 12, y + 256};
    DrawTextW(memDc, arke_win::toWide(meta).c_str(), -1, &mtRc, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT hit{x, y, x + cardW, y + cardH};
    s->hitZones.push_back({hit, m.id});
  }
  SelectObject(memDc, oldF);
}

void paintSkyView(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  auto list = s->filteredMemories();
  auto theme = s->store->activeTheme();
  Gdiplus::Color fg = arke_win::toGpColor(theme.fg);
  Gdiplus::Color muted = arke_win::toGpColor(theme.fgMuted);
  Gdiplus::Color accent = arke_win::toGpColor(theme.accent);
  Gdiplus::Color line = arke_win::toGpColor(theme.line);

  float cx = w * 0.5f;
  float cy = 96.0f + (h - 96.0f) * 0.5f;
  float maxR = std::min(w, h - 104) * 0.41f;

  Gdiplus::Pen ringP(Gdiplus::Color(135, line.GetR(), line.GetG(), line.GetB()), 1.0f);
  ringP.SetDashStyle(Gdiplus::DashStyleDot);
  for (int k = 1; k <= 3; ++k) {
    float rr = maxR * (k / 3.0f);
    g.DrawEllipse(&ringP, cx - rr, cy - rr * 0.85f, rr * 2, rr * 1.70f);
  }

  s->hitZones.clear();
  if (list.empty()) return;

  std::unordered_map<std::string, Gdiplus::Color> moodCols;
  for (const auto& md : s->store->allMoods()) moodCols[md.value] = arke_win::toGpColor(md.color);

  std::vector<Gdiplus::PointF> pts;
  for (size_t i = 0; i < list.size(); ++i) {
    double angle = i * 2.39996;
    double radius = maxR * std::sqrt((i + 0.6) / std::max<size_t>(1, list.size()));
    pts.emplace_back(static_cast<float>(cx + std::cos(angle) * radius),
                     static_cast<float>(cy + std::sin(angle) * radius * 0.85));
  }

  Gdiplus::Pen connP(Gdiplus::Color(55, accent.GetR(), accent.GetG(), accent.GetB()), 1.0f);
  for (size_t i = 0; i < list.size(); ++i) {
    for (size_t j = i + 1; j < list.size(); ++j) {
      if (list[i].mood == list[j].mood) g.DrawLine(&connP, pts[i], pts[j]);
    }
  }

  SetBkMode(memDc, TRANSPARENT);
  HFONT oldF = static_cast<HFONT>(SelectObject(memDc, s->fBody));
  SetTextColor(memDc, s->br.cFg);
  Gdiplus::Pen nodeP(fg, 1.2f);
  for (size_t i = 0; i < list.size(); ++i) {
    Gdiplus::Color mc = moodCols.count(list[i].mood) ? moodCols[list[i].mood] : accent;
    Gdiplus::SolidBrush halo(Gdiplus::Color(70, mc.GetR(), mc.GetG(), mc.GetB()));
    Gdiplus::SolidBrush dot(mc);
    g.FillEllipse(&halo, pts[i].X - 13.0f, pts[i].Y - 13.0f, 26.0f, 26.0f);
    g.FillEllipse(&dot, pts[i].X - 6.0f, pts[i].Y - 6.0f, 12.0f, 12.0f);
    g.DrawEllipse(&nodeP, pts[i].X - 6.0f, pts[i].Y - 6.0f, 12.0f, 12.0f);

    std::string snip = arke::storyToPlain(list[i].story).substr(0, 24);
    RECT tr{static_cast<LONG>(pts[i].X - 75), static_cast<LONG>(pts[i].Y + 11),
            static_cast<LONG>(pts[i].X + 75), static_cast<LONG>(pts[i].Y + 30)};
    DrawTextW(memDc, arke_win::toWide(snip).c_str(), -1, &tr, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT hit{static_cast<LONG>(pts[i].X - 14), static_cast<LONG>(pts[i].Y - 14),
             static_cast<LONG>(pts[i].X + 14), static_cast<LONG>(pts[i].Y + 14)};
    s->hitZones.push_back({hit, list[i].id});
  }
  SelectObject(memDc, oldF);
}

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  auto* s = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_CREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
      s = reinterpret_cast<AppState*>(cs->lpCreateParams);
      s->hwnd = hwnd;
      SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(s));

      s->fTitle = arke_win::createUiFont(20, true);
      s->fBody = arke_win::createUiFont(10, false);
      s->fBold = arke_win::createUiFont(10, true);
      s->logo = arke_win::loadPngResource(s->hInst, IDR_LOGO_MARK);

      auto mkBtn = [&](int id, const wchar_t* text) {
        HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                 0, 0, 80, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), s->hInst, nullptr);
        SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
        return b;
      };
      s->btnLanding = mkBtn(ID_BTN_LANDING, L"ARK-E");
      s->btnMemories = mkBtn(ID_BTN_MEMORIES, L"Memories");
      s->btnSky = mkBtn(ID_BTN_SKY, L"Sky");
      s->btnShuffle = mkBtn(ID_BTN_SHUFFLE, L"Shuffle");
      s->btnAdd = mkBtn(ID_BTN_ADD, L"+ Add Memory");
      s->btnTheme = mkBtn(ID_BTN_THEME, L"Themes");
      s->btnSettings = mkBtn(ID_BTN_SETTINGS, L"Options");
      s->btnAbout = mkBtn(ID_BTN_ABOUT, L"About");
      s->btnEnter = mkBtn(ID_BTN_ENTER, L"ENTER");
      s->btnAddHero = mkBtn(ID_BTN_ADD_HERO, L"+ Add Memory");

      s->edSearch = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL,
                                    0, 0, 200, 26, hwnd, reinterpret_cast<HMENU>(ID_ED_SEARCH), s->hInst, nullptr);
      SendMessageW(s->edSearch, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);

      s->cbMood = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
                                  0, 0, 200, 220, hwnd, reinterpret_cast<HMENU>(ID_CB_MOOD), s->hInst, nullptr);
      SendMessageW(s->cbMood, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);

      // Tray Icon setup
      s->nid.cbSize = sizeof(NOTIFYICONDATAW);
      s->nid.hWnd = hwnd;
      s->nid.uID = 1;
      s->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
      s->nid.uCallbackMessage = WM_TRAY_ICON;
      s->nid.hIcon = LoadIconW(s->hInst, MAKEINTRESOURCEW(IDI_ARKE_ICON));
      wcsncpy(s->nid.szTip, L"ARK-E · Personal Memory Archive", 127);
      s->trayAdded = Shell_NotifyIconW(NIM_ADD, &s->nid) != FALSE;

      s->rebuildThumbCache();
      s->refreshTranslationsAndTheme();
      SetTimer(hwnd, TIMER_ORBIT, 33, nullptr);
      return 0;
    }
    case WM_SIZE:
      if (s) s->layoutControls();
      return 0;
    case WM_TIMER:
      if (s && wp == TIMER_ORBIT && s->page == 0 && IsWindowVisible(hwnd)) {
        s->phase += 0.014;
        if (s->phase > 628.3185) s->phase -= 628.3185;
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_MOUSEWHEEL:
      if (s && s->page == 1) {
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        s->scrollY = std::clamp(s->scrollY - delta / 2, 0, s->maxScrollY);
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    case WM_LBUTTONDOWN:
      if (s) {
        POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        for (const auto& hz : s->hitZones) {
          if (PtInRect(&hz.rc, pt)) {
            openMemoryModal(s, hz.memoryId);
            return 0;
          }
        }
      }
      return 0;
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT:
      if (s) {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT cr; GetClientRect(hwnd, &cr);
        int w = std::max<int>(1, cr.right - cr.left);
        int h = std::max<int>(1, cr.bottom - cr.top);

        HDC memDc = CreateCompatibleDC(hdc);
        HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
        HBITMAP oldBmp = static_cast<HBITMAP>(SelectObject(memDc, memBmp));

        FillRect(memDc, &cr, s->br.bg);
        RECT hdr{0, 0, w, 54};
        FillRect(memDc, &hdr, s->br.bg2);

        Gdiplus::Graphics g(memDc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::Pen lineP(arke_win::toGpColor(s->store->activeTheme().line), 1.0f);
        g.DrawLine(&lineP, 0, 54, w, 54);

        if (s->page == 0) paintLandingScene(g, memDc, s, w, h);
        else if (s->page == 1) paintCardsView(g, memDc, s, w, h);
        else paintSkyView(g, memDc, s, w, h);

        BitBlt(hdc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
        SelectObject(memDc, oldBmp);
        DeleteObject(memBmp);
        DeleteDC(memDc);
        EndPaint(hwnd, &ps);
        return 0;
      }
      break;
    case WM_TRAY_ICON:
      if (s) {
        if (lp == WM_LBUTTONDBLCLK) {
          ShowWindow(hwnd, SW_SHOW);
          SetForegroundWindow(hwnd);
        } else if (lp == WM_RBUTTONUP) {
          POINT pt{}; GetCursorPos(&pt);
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
    case WM_COMMAND:
      if (s) {
        int id = LOWORD(wp), code = HIWORD(wp);
        switch (id) {
          case ID_BTN_LANDING: s->page = 0; s->layoutControls(); InvalidateRect(hwnd, nullptr, FALSE); break;
          case ID_BTN_MEMORIES: case ID_BTN_ENTER: s->page = 1; s->layoutControls(); InvalidateRect(hwnd, nullptr, FALSE); break;
          case ID_BTN_SKY: s->page = 2; s->layoutControls(); InvalidateRect(hwnd, nullptr, FALSE); break;
          case ID_BTN_SHUFFLE: {
            const auto& all = s->store->memories();
            if (!all.empty()) {
              static std::mt19937 rng{std::random_device{}()};
              std::uniform_int_distribution<size_t> dist(0, all.size() - 1);
              openMemoryModal(s, all[dist(rng)].id);
            }
            break;
          }
          case ID_BTN_ADD: case ID_BTN_ADD_HERO: case ID_TRAY_ADD:
            ShowWindow(hwnd, SW_SHOW);
            SetForegroundWindow(hwnd);
            if (arke_win::showAddEditMemoryModal(hwnd, s->hInst, *s->store, std::nullopt)) {
              s->rebuildThumbCache();
              s->refreshTranslationsAndTheme();
            }
            break;
          case ID_BTN_THEME:
            arke_win::showThemeStudioModal(hwnd, s->hInst, *s->store, [s]() { s->refreshTranslationsAndTheme(); });
            s->refreshTranslationsAndTheme();
            break;
          case ID_BTN_SETTINGS:
            arke_win::showSettingsModal(hwnd, s->hInst, *s->store, [s]() {
              s->rebuildThumbCache();
              s->refreshTranslationsAndTheme();
            });
            break;
          case ID_BTN_ABOUT:
            arke_win::showAboutModal(hwnd, s->hInst, s->store->language(), s->store->activeTheme());
            break;
          case ID_ED_SEARCH:
            if (code == EN_CHANGE) { s->scrollY = 0; InvalidateRect(hwnd, nullptr, FALSE); }
            break;
          case ID_CB_MOOD:
            if (code == CBN_SELCHANGE) { s->scrollY = 0; InvalidateRect(hwnd, nullptr, FALSE); }
            break;
          case ID_TRAY_SHOW:
            ShowWindow(hwnd, SW_SHOW);
            SetForegroundWindow(hwnd);
            break;
          case ID_TRAY_QUIT:
            s->forceQuit = true;
            DestroyWindow(hwnd);
            break;
        }
      }
      return 0;
    case WM_CLOSE:
      if (s && !s->forceQuit && s->store->startupSettings().closeToTray && s->trayAdded) {
        ShowWindow(hwnd, SW_HIDE);
        return 0;
      }
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      KillTimer(hwnd, TIMER_ORBIT);
      if (s && s->trayAdded) Shell_NotifyIconW(NIM_DELETE, &s->nid);
      if (s) {
        DeleteObject(s->fTitle);
        DeleteObject(s->fBody);
        DeleteObject(s->fBold);
      }
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow) {
  HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Local\\ArkEDesktopSingleton");
  if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
    CloseHandle(hMutex);
    return 0;
  }

  INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
  InitCommonControlsEx(&icc);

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

  DWORD exStyle = arke::isRtlLanguage(store.language()) ? WS_EX_LAYOUTRTL : 0;
  HWND hwnd = CreateWindowExW(exStyle, L"ArkEWin32Main", L"ARK-E",
                              WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1120, 740,
                              nullptr, nullptr, hInst, &state);

  bool startInTray = false;
  std::wstring cmd = GetCommandLineW();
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

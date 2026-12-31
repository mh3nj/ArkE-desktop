#include <cwctype>
#include <map>
#include <random>
#include <unordered_map>

#include "win_common.hpp"
#include "gift_render.hpp"
#include "lan_sync.hpp"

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

enum Modal { M_NONE = 0, M_ADDEDIT, M_DETAIL, M_GIFT, M_THEME, M_OPTIONS, M_ABOUT, M_SYNC };
enum ConfirmKind { CF_NONE = 0, CF_RESET, CF_DEL_MEMORY, CF_DEL_REPLY, CF_DEL_THEME };

enum {
  ID_ENTER = 1, ID_ADD, ID_SEARCH, ID_SEARCH_INPUT, ID_MENU, ID_MENU_CLOSE,
  ID_VIEW_CONST, ID_VIEW_CARDS,
  ID_M_ADD, ID_M_EXPORT, ID_M_IMPORT, ID_M_SYNC, ID_M_THEME, ID_M_LANDING, ID_M_LANG, ID_M_OPTIONS, ID_M_RESET, ID_M_ABOUT,
  ID_SY_START, ID_SY_STOP, ID_SY_NOW, ID_SY_QUALITY,
  ID_LANG_BASE = 200,
  ID_CHIP_ALL = 300, ID_CHIP_BASE = 310,
  ID_MODAL_BACKDROP = 500, ID_MODAL_CLOSE,
  ID_AE_PICK = 520, ID_AE_SAVE, ID_AE_CANCEL, ID_AE_MOOD_BASE = 530, ID_AE_NEWMOOD = 546, ID_AE_CM_ADD = 547,
  ID_AE_CM_COLOR_BASE = 550,
  ID_DT_EDIT = 600, ID_DT_GIFT, ID_DT_FORGET, ID_DT_SEND, ID_DT_ATTACH, ID_DT_TARGET_CLEAR,
  ID_DT_REPLY_BASE = 620, ID_DT_DELREPLY_BASE = 660,
  ID_GF_SAVE = 700, ID_GF_STYLE_BASE = 710,
  ID_TH_FILTER_BASE = 800, ID_TH_ROW_BASE = 810, ID_TH_NEW = 850, ID_TH_VARIANT_BASE = 852,
  ID_TH_SWATCH_BASE = 856, ID_TH_APPLY = 862, ID_TH_SAVE, ID_TH_APPLYSAVE, ID_TH_DUP, ID_TH_DELRESET,
  ID_TH_PRESET_BASE = 900,
  ID_OP_LANG_BASE = 1000, ID_OP_TOGGLE_A = 1020, ID_OP_TOGGLE_B, ID_OP_TOGGLE_C, ID_OP_EXPORT, ID_OP_IMPORT,
  ID_OP_RESET,
  ID_AB_LINK_BASE = 1100,
  ID_CF_CANCEL = 1200, ID_CF_OK,
  ID_TRAY_SHOW = 2001, ID_TRAY_ADD = 2002, ID_TRAY_QUIT = 2003,
};

enum {
  F_SEARCH = 2000, F_STORY, F_LOCATION, F_CM_EMOJI, F_CM_NAME, F_REPLY, F_REPLY_LINK, F_SYNC_ADDR, F_SYNC_CODE,
  F_THEME_SEARCH, F_THEME_NAME, F_TOKEN_BASE = 2020, F_GIFT_TO = 2040, F_GIFT_MSG,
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

struct Pal {
  Gdiplus::Color bg, bg2, fg, muted, accent, onAccent, line;
  bool dark = true;
};

inline Gdiplus::Color colWithA(Gdiplus::Color c, int a) {
  return Gdiplus::Color(static_cast<BYTE>(std::clamp(a, 0, 255)), c.GetR(), c.GetG(), c.GetB());
}

inline Gdiplus::Color mixCol(Gdiplus::Color a, Gdiplus::Color b, float t) {
  auto mix = [t](int x, int y) { return static_cast<BYTE>(std::clamp(x + (y - x) * t, 0.0f, 255.0f)); };
  return Gdiplus::Color(255, mix(a.GetR(), b.GetR()), mix(a.GetG(), b.GetG()), mix(a.GetB(), b.GetB()));
}

inline RECT rcOf(float x, float y, float w, float h) {
  return {static_cast<LONG>(std::lround(x)), static_cast<LONG>(std::lround(y)),
          static_cast<LONG>(std::lround(x + w)), static_cast<LONG>(std::lround(y + h))};
}

inline Pal makePal(const arke::ThemeConfig& t) {
  Pal p;
  p.bg = arke_win::toGpColor(t.bg);
  p.bg2 = arke_win::toGpColor(t.bg2);
  p.fg = arke_win::toGpColor(t.fg);
  p.muted = arke_win::toGpColor(t.fgMuted);
  p.accent = arke_win::toGpColor(t.accent);
  p.onAccent = arke_win::toGpColor(arke::contrastOnAccent(t.accent));
  p.line = arke_win::toGpColor(t.line);
  p.dark = (t.variant != "light");
  return p;
}

struct SyncRecord {
  std::string address;
  std::string code;
  std::string name;
  std::string stamp;
  int count = 0;
  std::string lastSyncAt;
};

struct AppState {
  HINSTANCE hInst = nullptr;
  HWND hwnd = nullptr;
  arke::VaultStore* store = nullptr;
  arke_win::ThemeBrushes br;
  HFONT fBrand = nullptr, fDisplay = nullptr, fH1 = nullptr, fH2 = nullptr, fBody = nullptr,
        fMedium = nullptr, fSmall = nullptr, fTiny = nullptr, fIcons = nullptr;
  std::unique_ptr<Gdiplus::Bitmap> logo;
  std::unordered_map<std::string, std::unique_ptr<Gdiplus::Image>> thumbCache;

  NOTIFYICONDATAW nid{};
  bool trayAdded = false;
  bool forceQuit = false;

  // Hot Sync (LAN)
  arke_win::LanSyncServer syncServer;
  std::vector<std::string> syncAddresses;
  bool syncBusy = false;
  std::string syncStatus;
  bool syncStatusError = false;
  bool syncSmallPhotos = false;
  bool syncHistoryLoaded = false;
  std::vector<SyncRecord> syncHistory;

  int page = 0; // 0 = landing, 1 = 3D constellation, 2 = cards
  double phase = 0.0;
  double lastTime = 0.0;

  // 3D camera
  float yaw = 0.45f, pitch = 0.18f, camDist = 12.5f;
  float yawVel = 0.0f;
  bool dragging = false, dragMoved = false;
  POINT dragStart{}, lastDrag{};
  bool mouseTracking = false;

  // Chrome state
  bool menuOpen = false, langOpen = false;
  bool searchOpen = false;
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

  // Landing "memory waves": feathered photo sprites, slot state, repaint gate.
  struct LandingSlot { int sprite = 0; int prev = -1; float fadeStart = -100.0f; };
  std::vector<std::unique_ptr<Gdiplus::Bitmap>> landingSprites;
  std::vector<LandingSlot> landingSlots;
  int landingSlotLanes = 0;
  int landingSlotCount = 0;
  double landingNextSwap = 0.0;
  double landingPaintAcc = 0.0;

  // Overlays
  Modal modal = M_NONE;
  float modalAnim = 0.0f;
  float drawerAnim = 0.0f;
  float searchAnim = 0.0f;
  bool confirmOpen = false;
  float confirmAnim = 0.0f;
  ConfirmKind confirmKind = CF_NONE;
  std::wstring confirmTitle, confirmMsg;
  std::string confirmArg;

  // Custom text fields
  std::map<int, std::wstring> fields;
  int focusField = 0;

  // Add / Edit modal
  std::string editExistingId;
  bool editFromDetail = false;
  arke::fs::path editNewPhoto;
  std::unique_ptr<Gdiplus::Image> editPhotoImg;
  std::string editMoodValue = "quiet-joy";
  bool editNewMoodOpen = false;
  std::string editMoodColor = "#6bc577";
  std::wstring editError;

  // Detail modal
  std::string detailId;
  std::unique_ptr<Gdiplus::Image> detailPhoto;
  arke::fs::path replyAttach;
  std::optional<std::string> replyTarget;
  int replyScroll = 0, replyMaxScroll = 0;
  RECT replyListRect{};

  // Gift modal
  int giftStyle = 0;
  std::unique_ptr<Gdiplus::Bitmap> giftPreview;
  bool giftDirty = true;

  // Theme modal
  arke::ThemeConfig themeDraft;
  std::vector<arke::ThemeConfig> themeVisible;
  std::string themeFilter = "all";
  int themeScroll = 0, themeMaxScroll = 0;
  RECT themeListRect{};
  int themePalette = -1; // token index that shows palette, -1 = none

  Pal pal() const { return makePal(store->activeTheme()); }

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
    if (hwnd) InvalidateRect(hwnd, nullptr, FALSE);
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
    rebuildLandingSprites();
  }

  // Bake every memory photo into a small sprite once. Each keeps its own
  // ratio. Neutral tone, a little horizontal haze, and edges that fade to
  // fully transparent (no circle, no frame).
  void rebuildLandingSprites() {
    landingSprites.clear();
    landingSlots.clear();
    landingSlotLanes = 0;
    landingSlotCount = 0;
    landingNextSwap = 0.0;
    const auto& mems = store->memories();
    if (mems.empty()) return;
    std::vector<int> order(mems.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = static_cast<int>(i);
    for (size_t i = order.size(); i > 1; --i) {
      std::swap(order[i - 1], order[rand() % static_cast<int>(i)]);
    }
    const int take = static_cast<int>(mems.size());
    auto drawPhoto = [](Gdiplus::Graphics& g, Gdiplus::Image* img, float dx, float dy, float dw, float dh,
                        float alpha) {
      Gdiplus::ColorMatrix cm = {};
      cm.m[0][0] = 1.0f; cm.m[1][1] = 1.0f; cm.m[2][2] = 1.0f;
      cm.m[3][3] = alpha; cm.m[4][4] = 1.0f;
      Gdiplus::ImageAttributes ia;
      ia.SetColorMatrix(&cm);
      g.DrawImage(img, Gdiplus::RectF(dx, dy, dw, dh), 0.0f, 0.0f,
                  static_cast<float>(img->GetWidth()), static_cast<float>(img->GetHeight()),
                  Gdiplus::UnitPixel, &ia);
    };
    for (int k = 0; k < take; ++k) {
      const auto& m = mems[order[k]];
      auto pth = store->resolveMediaPath(m.thumbnailPath.empty() ? m.photoPath : m.thumbnailPath);
      if (!arke::fs::exists(pth)) continue;
      Gdiplus::Image src(pth.wstring().c_str());
      if (src.GetLastStatus() != Gdiplus::Ok) continue;
      float iw = static_cast<float>(src.GetWidth());
      float ih = static_cast<float>(src.GetHeight());
      if (iw <= 0.0f || ih <= 0.0f) continue;
      // Keep the photo's own ratio exactly. No crop, no forced shape.
      float aspect = iw / ih;
      int SH = 220;
      int SW = std::max(1, static_cast<int>(std::lround(SH * aspect)));
      if (SW > 480) {
        SW = 480;
        SH = std::max(1, static_cast<int>(std::lround(SW / aspect)));
      }
      auto bmp = std::make_unique<Gdiplus::Bitmap>(SW, SH, PixelFormat32bppPARGB);
      if (bmp->GetLastStatus() != Gdiplus::Ok) continue;
      {
        Gdiplus::Graphics g(bmp.get());
        g.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        g.Clear(Gdiplus::Color(0, 0, 0, 0));
        const float wF = static_cast<float>(SW);
        const float hF = static_cast<float>(SH);
        const float offs[5] = {-5.0f, -2.5f, 0.0f, 2.5f, 5.0f};
        for (float o : offs) drawPhoto(g, &src, o, 0.0f, wF, hF, 0.28f);
        drawPhoto(g, &src, 0.0f, 0.0f, wF, hF, 0.50f);
      }
      // Neutral tone + soft transparent border, per pixel.
      Gdiplus::BitmapData bd{};
      Gdiplus::Rect r(0, 0, SW, SH);
      if (bmp->LockBits(&r, Gdiplus::ImageLockModeRead | Gdiplus::ImageLockModeWrite,
                        PixelFormat32bppPARGB, &bd) == Gdiplus::Ok) {
        BYTE* base = static_cast<BYTE*>(bd.Scan0);
        const float fe = std::max(3.0f, SH * 0.14f);
        for (int y = 0; y < SH; ++y) {
          BYTE* row = base + y * bd.Stride;
          float ey = std::clamp(std::min(static_cast<float>(y), static_cast<float>(SH - 1 - y)) / fe, 0.0f, 1.0f);
          ey = ey * ey * (3.0f - 2.0f * ey);
          for (int x = 0; x < SW; ++x) {
            BYTE bb = row[x * 4 + 0], gg = row[x * 4 + 1], rr = row[x * 4 + 2], aa = row[x * 4 + 3];
            if (aa == 0) continue;
            float ex = std::clamp(std::min(static_cast<float>(x), static_cast<float>(SW - 1 - x)) / fe, 0.0f, 1.0f);
            ex = ex * ex * (3.0f - 2.0f * ex);
            float f = ex * ey * 0.82f;
            float af = aa / 255.0f;
            float sr = rr / af, sg = gg / af, sb = bb / af;
            float lum = 0.2126f * sr + 0.7152f * sg + 0.0722f * sb;
            float nr = (sr * 0.1f + lum * 0.9f) * 0.86f;
            float ng = (sg * 0.1f + lum * 0.9f) * 0.86f;
            float nb = (sb * 0.1f + lum * 0.9f) * 0.86f;
            float na = af * f;
            row[x * 4 + 0] = static_cast<BYTE>(std::clamp(nb * na, 0.0f, 255.0f));
            row[x * 4 + 1] = static_cast<BYTE>(std::clamp(ng * na, 0.0f, 255.0f));
            row[x * 4 + 2] = static_cast<BYTE>(std::clamp(nr * na, 0.0f, 255.0f));
            row[x * 4 + 3] = static_cast<BYTE>(std::clamp(255.0f * na, 0.0f, 255.0f));
          }
        }
        bmp->UnlockBits(&bd);
      }
      landingSprites.push_back(std::move(bmp));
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
    if (hwnd) InvalidateRect(hwnd, nullptr, TRUE);
  }
};

// ---------------------------------------------------------------- helpers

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

inline void fillCircle(Gdiplus::Graphics& g, Gdiplus::Color c, float x, float y, float d) {
  Gdiplus::SolidBrush b(c);
  g.FillEllipse(&b, x, y, d, d);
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
  DrawTextW(dc, text.c_str(), -1, &rc, flags | DT_NOPREFIX);
  SelectObject(dc, old);
}

inline void drawTextAt(HDC dc, HFONT f, Gdiplus::Color color, const std::wstring& text,
                       float x, float y, float w, float h, UINT flags) {
  drawTextGdi(dc, f, color, text, rcOf(x, y, w, h), flags);
}

inline std::string trS(const std::string& lang, const char* key) {
  return arke::tr(lang, key);
}

inline std::wstring trW(const std::string& lang, const char* key) {
  return arke_win::toWide(arke::tr(lang, key));
}

inline HFONT mkFont(int px, int weight, const wchar_t* face) {
  return CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                     CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

void addZone(AppState* s, float x, float y, float w, float h, int id) {
  UiZone z{};
  z.rc = rcOf(x, y, w, h);
  z.id = id;
  s->zones.push_back(z);
}

inline bool isFieldZone(int id) { return id >= F_SEARCH && id < F_SEARCH + 200; }

std::vector<std::wstring> wrapText(HDC dc, HFONT font, const std::wstring& text, int maxW) {
  std::vector<std::wstring> lines;
  std::wstring cur;
  for (size_t i = 0; i < text.size(); ++i) {
    wchar_t ch = text[i];
    if (ch == L'\n') { lines.push_back(cur); cur.clear(); continue; }
    cur.push_back(ch);
    if (measureText(dc, font, cur).cx > maxW && cur.size() > 1) {
      wchar_t last = cur.back();
      cur.pop_back();
      size_t sp = cur.find_last_of(L' ');
      if (sp != std::wstring::npos && sp > 0 && sp + 1 < cur.size()) {
        std::wstring rest = cur.substr(sp + 1);
        cur.erase(sp);
        lines.push_back(cur);
        cur = rest;
        cur.push_back(last);
      } else {
        lines.push_back(cur);
        cur.clear();
        cur.push_back(last);
      }
    }
  }
  lines.push_back(cur);
  return lines;
}

void drawImageCover(Gdiplus::Graphics& g, Gdiplus::Image* img, float x, float y, float w, float h, float radius) {
  if (!img || img->GetLastStatus() != Gdiplus::Ok || img->GetWidth() == 0 || img->GetHeight() == 0) return;
  Gdiplus::GraphicsState st = g.Save();
  Gdiplus::GraphicsPath clip;
  addRoundRect(clip, x, y, w, h, radius);
  g.SetClip(&clip);
  float iw = static_cast<float>(img->GetWidth()), ih = static_cast<float>(img->GetHeight());
  float sc = std::max(w / iw, h / ih);
  float dw = iw * sc, dh = ih * sc;
  g.DrawImage(img, x + (w - dw) * 0.5f, y + (h - dh) * 0.5f, dw, dh);
  g.Restore(st);
}

// ---------------------------------------------------------------- primitives

void drawPill(AppState* s, Gdiplus::Graphics& g, HDC dc, float x, float y, float w, float h,
              const std::wstring& text, HFONT font, Gdiplus::Color fill, Gdiplus::Color border,
              Gdiplus::Color fg, bool hover, int zoneId) {
  if (hover) {
    Gdiplus::Color m = mixCol(fill, fg, 0.10f);
    fill = colWithA(m, std::min(255, static_cast<int>(fill.GetA()) + 34));
  }
  fillRound(g, fill, x, y, w, h, h * 0.5f);
  strokeRound(g, border, 1.0f, x, y, w, h, h * 0.5f);
  drawTextGdi(dc, font, fg, text, rcOf(x, y, w, h), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  if (zoneId >= 0) addZone(s, x, y, w, h, zoneId);
}

// styles: 0 ghost, 1 accent, 2 danger, 3 soft
void drawButton(AppState* s, Gdiplus::Graphics& g, HDC dc, const Pal& p, float x, float y, float w, float h,
                const std::wstring& label, int zoneId, int style, bool enabled = true) {
  bool hov = enabled && s->hoverId == zoneId;
  Gdiplus::Color fill, border, fg;
  if (style == 1) {
    fill = p.accent;
    if (hov) fill = mixCol(fill, Gdiplus::Color(255, 255, 255, 255), 0.14f);
    border = p.accent;
    fg = p.onAccent;
  } else if (style == 2) {
    fill = colWithA(Gdiplus::Color(248, 113, 113), hov ? 52 : 26);
    border = colWithA(Gdiplus::Color(248, 113, 113), hov ? 210 : 130);
    fg = Gdiplus::Color(255, 252, 165, 165);
  } else if (style == 3) {
    fill = mixCol(p.bg2, p.fg, hov ? 0.15f : 0.08f);
    border = colWithA(p.line, 220);
    fg = p.fg;
  } else {
    fill = mixCol(p.bg2, p.fg, hov ? 0.12f : 0.04f);
    border = colWithA(p.line, 210);
    fg = p.fg;
  }
  if (!enabled) {
    fill = mixCol(p.bg2, p.fg, 0.03f);
    border = colWithA(p.line, 110);
    fg = colWithA(p.muted, 130);
  }
  float rad = std::min(h * 0.5f, 14.0f);
  fillRound(g, fill, x, y, w, h, rad);
  strokeRound(g, border, 1.0f, x, y, w, h, rad);
  drawTextGdi(dc, s->fMedium, fg, label, rcOf(x, y, w, h), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  if (zoneId >= 0 && enabled) addZone(s, x, y, w, h, zoneId);
}

void drawCloseButton(AppState* s, Gdiplus::Graphics& g, const Pal& p, float x, float y) {
  bool hov = s->hoverId == ID_MODAL_CLOSE;
  fillRound(g, mixCol(p.bg2, p.fg, hov ? 0.15f : 0.05f), x, y, 32, 32, 16);
  strokeRound(g, colWithA(p.line, 220), 1.0f, x, y, 32, 32, 16);
  Gdiplus::Pen pen(p.fg, 1.5f);
  pen.SetStartCap(Gdiplus::LineCapRound);
  pen.SetEndCap(Gdiplus::LineCapRound);
  g.DrawLine(&pen, x + 11.5f, y + 11.5f, x + 20.5f, y + 20.5f);
  g.DrawLine(&pen, x + 20.5f, y + 11.5f, x + 11.5f, y + 20.5f);
  addZone(s, x, y, 32, 32, ID_MODAL_CLOSE);
}

void drawPanel(Gdiplus::Graphics& g, const Pal& p, float x, float y, float w, float h) {
  for (int i = 4; i >= 1; --i) {
    fillRound(g, Gdiplus::Color(static_cast<BYTE>(16 - i * 2), 0, 0, 0), x - i * 5, y - i * 4 + 10,
              w + i * 10, h + i * 8, 26 + i * 4);
  }
  fillRound(g, p.bg, x, y, w, h, 24);
  strokeRound(g, colWithA(p.line, 230), 1.2f, x, y, w, h, 24);
}

void drawBackdrop(Gdiplus::Graphics& g, int w, int h, int alpha) {
  fillRectGp(g, Gdiplus::Color(static_cast<BYTE>(std::clamp(alpha, 0, 255)), 0, 0, 0), 0.0f, 0.0f,
             static_cast<float>(w), static_cast<float>(h));
}

void drawModalHeader(AppState* s, Gdiplus::Graphics& g, HDC dc, const Pal& p, float px, float py, float pw,
                     const std::wstring& title, const std::wstring& subtitle) {
  drawTextAt(dc, s->fH1, p.fg, title, px + 30, py + 22, pw - 110, 34, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  if (!subtitle.empty())
    drawTextAt(dc, s->fSmall, p.muted, subtitle, px + 30, py + 56, pw - 110, 20, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
  drawCloseButton(s, g, p, px + pw - 52, py + 22);
}

void drawSingleInput(AppState* s, Gdiplus::Graphics& g, HDC dc, const Pal& p, int id, float x, float y, float w, float h,
                     const std::wstring& placeholder) {
  bool focused = (s->focusField == id);
  Gdiplus::Color fill = p.dark ? mixCol(p.bg2, Gdiplus::Color(255, 255, 255, 255), 0.05f)
                               : mixCol(p.bg2, Gdiplus::Color(255, 0, 0, 0), 0.04f);
  fillRound(g, fill, x, y, w, h, 11.0f);
  strokeRound(g, focused ? colWithA(p.accent, 215) : colWithA(p.line, 220), focused ? 1.5f : 1.0f, x, y, w, h, 11.0f);
  addZone(s, x, y, w, h, id);
  const std::wstring& txt = s->fields[id];
  int saved = SaveDC(dc);
  IntersectClipRect(dc, static_cast<int>(x + 4), static_cast<int>(y + 2), static_cast<int>(x + w - 4), static_cast<int>(y + h - 2));
  if (txt.empty()) {
    if (!placeholder.empty())
      drawTextAt(dc, s->fBody, colWithA(p.muted, 160), placeholder, x + 12, y, w - 24, h,
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  } else {
    SIZE sz = measureText(dc, s->fBody, txt);
    float off = 0;
    if (sz.cx > w - 26) off = static_cast<float>(sz.cx - (w - 26)) + 2.0f;
    drawTextAt(dc, s->fBody, p.fg, txt, x + 12 - off, y, w - 22 + off, h, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  }
  if (focused && (GetTickCount64() / 530) % 2 == 0) {
    SIZE sz = measureText(dc, s->fBody, txt);
    float cx = x + 12 + std::min(static_cast<float>(sz.cx), w - 26) + 1;
    drawLineGp(g, colWithA(p.fg, 220), 1.4f, cx, y + h * 0.5f - 8, cx, y + h * 0.5f + 8);
  }
  RestoreDC(dc, saved);
}

void drawMultiInput(AppState* s, Gdiplus::Graphics& g, HDC dc, const Pal& p, int id, float x, float y, float w, float h,
                    const std::wstring& placeholder) {
  bool focused = (s->focusField == id);
  Gdiplus::Color fill = p.dark ? mixCol(p.bg2, Gdiplus::Color(255, 255, 255, 255), 0.05f)
                               : mixCol(p.bg2, Gdiplus::Color(255, 0, 0, 0), 0.04f);
  fillRound(g, fill, x, y, w, h, 14.0f);
  strokeRound(g, focused ? colWithA(p.accent, 215) : colWithA(p.line, 220), focused ? 1.5f : 1.0f, x, y, w, h, 14.0f);
  addZone(s, x, y, w, h, id);
  const std::wstring& txt = s->fields[id];
  int saved = SaveDC(dc);
  IntersectClipRect(dc, static_cast<int>(x + 5), static_cast<int>(y + 4), static_cast<int>(x + w - 5), static_cast<int>(y + h - 4));
  const float lineH = 21.0f;
  int maxLines = std::max(1, static_cast<int>((h - 18.0f) / lineH));
  if (txt.empty()) {
    if (!placeholder.empty())
      drawTextAt(dc, s->fBody, colWithA(p.muted, 160), placeholder, x + 14, y + 10, w - 28, h - 16,
                 DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
  } else {
    auto lines = wrapText(dc, s->fBody, txt, static_cast<int>(w - 30));
    int start = std::max(0, static_cast<int>(lines.size()) - maxLines);
    float ly = y + 10.0f;
    for (int i = start; i < static_cast<int>(lines.size()); ++i) {
      drawTextAt(dc, s->fBody, p.fg, lines[i], x + 14, ly, w - 28, lineH, DT_LEFT | DT_SINGLELINE);
      ly += lineH;
    }
    if (focused && (GetTickCount64() / 530) % 2 == 0) {
      int lastIdx = static_cast<int>(lines.size()) - 1;
      SIZE sz = measureText(dc, s->fBody, lines[lastIdx]);
      float cx = x + 14 + static_cast<float>(sz.cx) + 1;
      float cy = y + 10 + static_cast<float>(lastIdx - start) * lineH;
      drawLineGp(g, colWithA(p.fg, 220), 1.4f, cx, cy + 2, cx, cy + 18);
    }
  }
  RestoreDC(dc, saved);
}

void drawSwitch(AppState* s, Gdiplus::Graphics& g, const Pal& p, float x, float y, bool on, int zoneId) {
  float w = 40, h = 22;
  fillRound(g, on ? p.accent : mixCol(p.bg2, p.fg, 0.14f), x, y, w, h, 11);
  strokeRound(g, on ? p.accent : colWithA(p.line, 230), 1.0f, x, y, w, h, 11);
  fillCircle(g, on ? p.onAccent : p.fg, x + (on ? w - 19.0f : 3.0f), y + 3.0f, 16.0f);
  addZone(s, x, y, w, h, zoneId);
}

void drawScrollbar(Gdiplus::Graphics& g, const Pal& p, float x, float y, float h, int scroll, int maxScroll) {
  if (maxScroll <= 0) return;
  fillRound(g, colWithA(p.fg, 24), x, y, 4, h, 2);
  float frac = h / (h + static_cast<float>(maxScroll));
  float thumb = std::max(24.0f, h * frac);
  float t = static_cast<float>(scroll) / static_cast<float>(maxScroll);
  float ty = y + (h - thumb) * t;
  fillRound(g, colWithA(p.fg, 110), x, ty, 4, thumb, 2);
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
  Gdiplus::Color hi = mixCol(c, white, 0.55f);
  Gdiplus::Color lo = mixCol(c, black, 0.62f);
  bgb.SetCenterColor(colWithA(hi, static_cast<int>(255 * att)));
  Gdiplus::Color loSur = colWithA(lo, static_cast<int>(255 * att));
  bgb.SetSurroundColors(&loSur, &cnt);
  bgb.SetCenterPoint(Gdiplus::PointF(x - r * 0.35f, y - r * 0.35f));
  g.FillPath(&bgb, &bp);

  Gdiplus::Color rimColor = colWithA(mixCol(c, white, 0.35f), static_cast<int>(110 * att));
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
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  const auto& all = s->store->memories();
  const float Wf = static_cast<float>(w);
  const float Hf = static_cast<float>(h);
  const bool dark = p.dark;
  const float t = static_cast<float>(s->phase);

  // Full-window memory slideshow.
  //   - Images do NOT move. They are drawn full-window and stay put.
  //   - Every image covers the whole window (cover fit), so there are no
  //     borders, no letterbox, and no gaps.
  //   - A new image is picked at random from ALL memories. When it changes,
  //     the old one fades out and the new one fades in (crossfade).
  //   - At any moment at most two images are visible: the outgoing one and
  //     the incoming one. They never stack a third on top.

  // Thumbnails are cached and rebuilt only when memories change.
  const int n = static_cast<int>(all.size());
  if (n <= 0) {
    // No memories: a quiet placeholder so the screen is never empty-looking.
    fillRectGp(g, p.bg2, 0.0f, 0.0f, Wf, Hf);

    Gdiplus::Color fg(255, 245, 245, 248);
    float titleY = Hf * 0.42f;
    drawTextAt(memDc, s->fDisplay, fg, trW(lang, "landing.title"), 24, titleY, Wf - 48, 46,
               DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    drawTextAt(memDc, s->fSmall, colWithA(p.fg, 150), trW(lang, "app.tagline"), 24, titleY + 44, Wf - 48, 20,
               DT_CENTER | DT_SINGLELINE);
    drawTextAt(memDc, s->fSmall, colWithA(p.muted, 220), arke_win::toWide(trS(lang, "landing.noMemories")), 24,
               titleY + 80, Wf - 48, 20, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    std::wstring enterLabel = trW(lang, "landing.button");
    SIZE esz = measureText(memDc, s->fMedium, enterLabel);
    float ew = static_cast<float>(std::max<LONG>(220, esz.cx + 80));
    float ex = Wf * 0.5f - ew * 0.5f;
    float ey = Hf - 96.0f;
    bool hoverEnter = (s->hoverId == ID_ENTER);
    if (hoverEnter) fillRound(g, Gdiplus::Color(18, 255, 255, 255), ex, ey, ew, 46.0f, 10.0f);
    strokeRound(g, colWithA(p.fg, hoverEnter ? 120 : 70), 1.0f, ex, ey, ew, 46.0f, 10.0f);
    drawTextGdi(memDc, s->fMedium, colWithA(p.fg, 235), enterLabel, rcOf(ex, ey, ew, 46),
                DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    addZone(s, ex, ey, ew, 46.0f, ID_ENTER);
    return;
  }

  // --- memory waves: organized curved lanes of photos. Each lane is a
  // gently bent rail drifting slowly in its own direction. Photos sit still
  // on the rail, keep their own ratio, and have soft transparent borders.
  // Now and then a random slot fades from its old photo to a new one. ---
  const auto& sprites = s->landingSprites;
  if (!sprites.empty()) {
    const float fadeDur = 1.4f;
    const float aspectMax = 2.2f;
    const int laneCount = std::clamp<int>(static_cast<int>(std::lround(Hf / 210.0f)), 4, 7);
    const float band = Hf / static_cast<float>(laneCount);
    const float tileH = band * 0.37f;
    const float ampBase = band * 0.185f;
    const float pitch = tileH * (aspectMax + 0.25f);
    const int count = static_cast<int>(std::ceil((Wf + 2.0f * pitch) / pitch)) + 1;
    const float totalLen = static_cast<float>(count) * pitch;
    const int totalSlots = laneCount * count;
    if (s->landingSlotLanes != laneCount || s->landingSlotCount != count ||
        static_cast<int>(s->landingSlots.size()) != totalSlots) {
      s->landingSlotLanes = laneCount;
      s->landingSlotCount = count;
      s->landingSlots.assign(static_cast<size_t>(totalSlots), AppState::LandingSlot{});
      for (auto& sl : s->landingSlots) {
        sl.sprite = rand() % static_cast<int>(sprites.size());
        sl.prev = -1;
        sl.fadeStart = -100.0f;
      }
      s->landingNextSwap = static_cast<double>(t) + 0.5 + (static_cast<double>(rand()) / RAND_MAX) * 0.9;
    }
    if (sprites.size() > 1 && static_cast<double>(t) >= s->landingNextSwap) {
      int idx = rand() % totalSlots;
      auto& sl = s->landingSlots[static_cast<size_t>(idx)];
      int ns = rand() % static_cast<int>(sprites.size());
      int guard = 0;
      while (ns == sl.sprite && guard++ < 32) ns = rand() % static_cast<int>(sprites.size());
      sl.prev = sl.sprite;
      sl.sprite = ns;
      sl.fadeStart = t;
      s->landingNextSwap = static_cast<double>(t) + 0.7 + (static_cast<double>(rand()) / RAND_MAX) * 1.2;
    }
    g.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
    for (int i = 0; i < laneCount; ++i) {
      const float dir = (i % 2 == 0) ? 1.0f : -1.0f;
      const float speed = 10.0f + static_cast<float>((i * 7) % 15);
      const float wavelength = Wf * (0.85f + 0.25f * (static_cast<float>((i * 37) % 11) / 10.0f));
      const float phase = static_cast<float>(i) * 1.3f;
      const float amp = ampBase * (0.85f + 0.15f * (static_cast<float>((i * 53) % 10) / 10.0f));
      const float offset0 = std::fmod(static_cast<float>(i) * 173.0f, pitch * 4.0f);
      const float centerY = (static_cast<float>(i) + 0.5f) * band;
      for (int k = 0; k < count; ++k) {
        float v = offset0 + t * speed * dir + static_cast<float>(k) * pitch;
        float x = std::fmod(v, totalLen);
        if (x < 0.0f) x += totalLen;
        x -= pitch;
        if (x > Wf + 2.0f || x + pitch < -2.0f) continue;
        const float cx = x + pitch * 0.5f;
        const float arg = (cx / wavelength) * 6.2831853f + phase;
        const float cy = centerY + amp * std::sin(arg);
        const float slope = amp * (6.2831853f / wavelength) * std::cos(arg);
        const float rot = std::atan(slope) * 0.55f;
        auto& sl = s->landingSlots[static_cast<size_t>(i * count + k)];
        const float fade = std::clamp((t - sl.fadeStart) / fadeDur, 0.0f, 1.0f);
        const float ease = fade * fade * (3.0f - 2.0f * fade);
        auto drawSp = [&](int sIdx, float alpha) {
          if (alpha <= 0.001f || sIdx < 0 || sIdx >= static_cast<int>(sprites.size())) return;
          Gdiplus::Bitmap* sp = sprites[static_cast<size_t>(sIdx)].get();
          const float sw = static_cast<float>(sp->GetWidth());
          const float sh = static_cast<float>(sp->GetHeight());
          const float asp = sw / sh;
          float dw = tileH * asp;
          float dh = tileH;
          if (asp > aspectMax) {
            dw = tileH * aspectMax;
            dh = dw / asp;
          }
          Gdiplus::GraphicsState gs = g.Save();
          g.TranslateTransform(cx, cy);
          g.RotateTransform(rot * 57.29578f);
          Gdiplus::RectF dst(-dw * 0.5f, -dh * 0.5f, dw, dh);
          if (alpha >= 0.999f) {
            g.DrawImage(sp, dst, 0.0f, 0.0f, sw, sh, Gdiplus::UnitPixel);
          } else {
            Gdiplus::ColorMatrix cm = {};
            cm.m[0][0] = 1.0f; cm.m[1][1] = 1.0f; cm.m[2][2] = 1.0f;
            cm.m[3][3] = alpha; cm.m[4][4] = 1.0f;
            Gdiplus::ImageAttributes ia;
            ia.SetColorMatrix(&cm);
            g.DrawImage(sp, dst, 0.0f, 0.0f, sw, sh, Gdiplus::UnitPixel, &ia);
          }
          g.Restore(gs);
        };
        if (sl.prev >= 0 && fade < 1.0f) {
          drawSp(sl.prev, 1.0f);
          drawSp(sl.sprite, ease);
        } else {
          if (fade >= 1.0f) sl.prev = -1;
          drawSp(sl.sprite, 1.0f);
        }
      }
    }
  }

  // Overlay text colors.
  Gdiplus::Color fg(255, 245, 245, 248), muted(255, 165, 165, 178);

  // Scrims: soft center behind the text, top/bottom, and fading sides.
  {
    Gdiplus::GraphicsPath cpath;
    cpath.AddEllipse(Wf * 0.5f - Wf * 0.46f, Hf * 0.46f - Hf * 0.40f, Wf * 0.92f, Hf * 0.80f);
    Gdiplus::PathGradientBrush cpg(&cpath);
    Gdiplus::Color cc = colWithA(p.bg, dark ? 150 : 160);
    Gdiplus::Color ce = colWithA(p.bg, 0);
    cpg.SetCenterColor(cc);
    int ccnt = 1;
    cpg.SetSurroundColors(&ce, &ccnt);
    g.FillPath(&cpg, &cpath);

    Gdiplus::LinearGradientBrush top(Gdiplus::Point(0, 0), Gdiplus::Point(0, static_cast<INT>(Hf * 0.28f)),
                                    colWithA(p.bg, dark ? 150 : 160), colWithA(p.bg, 0));
    g.FillRectangle(&top, 0.0f, 0.0f, Wf, Hf * 0.28f);
    Gdiplus::LinearGradientBrush bot(Gdiplus::Point(0, static_cast<INT>(Hf * 0.74f)), Gdiplus::Point(0, Hf),
                                    colWithA(p.bg, 0), colWithA(p.bg, dark ? 225 : 230));
    g.FillRectangle(&bot, 0.0f, Hf * 0.74f, Wf, Hf * 0.26f);

    float sideW = Wf * 0.12f;
    Gdiplus::LinearGradientBrush lft(Gdiplus::Point(0, 0), Gdiplus::Point(static_cast<INT>(sideW), 0),
                                     colWithA(p.bg, dark ? 210 : 220), colWithA(p.bg, 0));
    g.FillRectangle(&lft, 0.0f, 0.0f, sideW, Hf);
    Gdiplus::LinearGradientBrush rgt(Gdiplus::Point(static_cast<INT>(Wf - sideW), 0),
                                     Gdiplus::Point(static_cast<INT>(Wf), 0),
                                     colWithA(p.bg, 0), colWithA(p.bg, dark ? 210 : 220));
    g.FillRectangle(&rgt, Wf - sideW, 0.0f, sideW, Hf);
  }

  float titleY = Hf * 0.42f;
  drawTextAt(memDc, s->fDisplay, fg, trW(lang, "landing.title"), 24, titleY, Wf - 48, 46,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  drawTextAt(memDc, s->fSmall, colWithA(p.fg, 150), trW(lang, "app.tagline"), 24, titleY + 44, Wf - 48, 20,
             DT_CENTER | DT_SINGLELINE);

  std::string hint = all.empty()
                         ? trS(lang, "landing.noMemories")
                         : (std::to_string(all.size()) + " " +
                            trS(lang, all.size() == 1 ? "common.memory_one" : "common.memory_other") +
                            " \u00B7 " + trS(lang, "landing.hint"));
  drawTextAt(memDc, s->fSmall, colWithA(muted, 235), arke_win::toWide(hint), 24, titleY + 74, Wf - 48, 20,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);

  std::wstring enterLabel = trW(lang, "landing.button");
  SIZE esz = measureText(memDc, s->fMedium, enterLabel);
  float ew = static_cast<float>(std::max<LONG>(220, esz.cx + 80));
  float ex = Wf * 0.5f - ew * 0.5f;
  float ey = Hf - 96.0f;
  bool hoverEnter = (s->hoverId == ID_ENTER);
  if (hoverEnter) fillRound(g, Gdiplus::Color(18, 255, 255, 255), ex, ey, ew, 46.0f, 10.0f);
  strokeRound(g, colWithA(p.fg, hoverEnter ? 120 : 70), 1.0f, ex, ey, ew, 46.0f, 10.0f);
  drawTextGdi(memDc, s->fMedium, colWithA(p.fg, 235), enterLabel, rcOf(ex, ey, ew, 46),
              DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  addZone(s, ex, ey, ew, 46.0f, ID_ENTER);

  // top-right menu button
  float bx = static_cast<float>(w) - 58.0f;
  bool hMenu = (s->hoverId == ID_MENU || s->menuOpen);
  fillRound(g, Gdiplus::Color(hMenu ? 60 : 30, 255, 255, 255), bx, 16.0f, 38.0f, 38.0f, 19.0f);
  strokeRound(g, Gdiplus::Color(hMenu ? 150 : 70, 255, 255, 255), 1.0f, bx, 16.0f, 38.0f, 38.0f, 19.0f);
  for (int i = 0; i < 3; ++i) {
    Gdiplus::Pen lp(Gdiplus::Color(200, 255, 255, 255), 1.5f);
    lp.SetStartCap(Gdiplus::LineCapRound);
    lp.SetEndCap(Gdiplus::LineCapRound);
    g.DrawLine(&lp, bx + 12.0f, 27.0f + i * 7.0f, bx + 26.0f, 27.0f + i * 7.0f);
  }
  addZone(s, bx, 16.0f, 38.0f, 38.0f, ID_MENU);

  RECT vr{static_cast<LONG>(w) - 96, static_cast<LONG>(h) - 28, static_cast<LONG>(w) - 20, static_cast<LONG>(h) - 10};
  drawTextGdi(memDc, s->fTiny, Gdiplus::Color(150, 255, 255, 255), L"v3.0.0", vr, DT_RIGHT | DT_SINGLELINE);
}

// ---------------------------------------------------------------- constellation

void paintConstellation(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  Gdiplus::Color bg(255, 0, 0, 0);
  fillRectGp(g, bg, 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h));

  s->ensureStars();
  for (const auto& st : s->stars) {
    float tw = 0.5f + 0.5f * std::sin(static_cast<float>(s->phase) * 1.3f + st.ph);
    Gdiplus::SolidBrush sb(Gdiplus::Color(static_cast<BYTE>(st.a * 0.45f * (0.35f + 0.65f * tw)), p.fg.GetR(), p.fg.GetG(), p.fg.GetB()));
    float x = st.x * w, y = st.y * h;
    g.FillEllipse(&sb, x - st.r * 0.7f, y - st.r * 0.7f, st.r * 1.4f, st.r * 1.4f);
  }

  auto list = s->filteredMemories();
  s->itemHits.clear();

  if (list.empty()) {
    std::wstring emptyMsg = s->store->memories().empty() ? trW(lang, "timeline.noMemories") : trW(lang, "common.noMatches");
    drawTextAt(memDc, s->fH2, colWithA(p.muted, 220), emptyMsg, 20, h * 0.5f - 44, w - 40, 28, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (s->store->memories().empty()) {
      std::wstring addLabel = L"+ " + trW(lang, "common.addMemory");
      SIZE asz = measureText(memDc, s->fMedium, addLabel);
      float aw = static_cast<float>(asz.cx + 64);
      drawButton(s, g, memDc, p, w * 0.5f - aw * 0.5f, h * 0.5f + 4, aw, 42.0f, addLabel, ID_ADD, 1);
    } else {
      drawTextAt(memDc, s->fSmall, colWithA(p.muted, 170), trW(lang, "constellation.tryDifferentWords"), 20, h * 0.5f, w - 40, 24, DT_CENTER | DT_SINGLELINE);
    }
    return;
  }

  float focal = (h * 0.5f) / std::tan(30.0f * static_cast<float>(PI) / 180.0f);
  float cx = w * 0.5f;
  float cy = h * 0.5f + 14.0f;
  float cyw = std::cos(s->yaw), syw = std::sin(s->yaw);
  float cp = std::cos(s->pitch), sp = std::sin(s->pitch);
  auto project = [&](const V3& pt, float& ox, float& oy, float& depth) -> bool {
    float x1 = pt.x * cyw + pt.z * syw;
    float z1 = -pt.x * syw + pt.z * cyw;
    float y2 = pt.y * cp - z1 * sp;
    float z2 = pt.y * sp + z1 * cp;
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
    return p.accent;
  };

  for (size_t i = 0; i + 1 < n; ++i) {
    float ax, ay, ad, bx, by, bd;
    if (!project(pos[i], ax, ay, ad) || !project(pos[i + 1], bx, by, bd)) continue;
    float att = std::clamp(1.3f - (ad - (s->camDist - 8.0f)) / 26.0f, 0.2f, 1.0f);
    Gdiplus::Pen ln(Gdiplus::Color(static_cast<BYTE>(46 * att), 255, 255, 255), 1.0f);
    g.DrawLine(&ln, ax, ay, bx, by);
  }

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
      Gdiplus::Pen core(colWithA(mc, 170), 2.2f);
      core.SetLineJoin(Gdiplus::LineJoinRound);
      g.DrawLines(&core, pts.data(), static_cast<INT>(pts.size()));
    }
  }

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
    hit.rc = rcOf(b.x - hit.r, b.y - hit.r, hit.r * 2, hit.r * 2);
    s->itemHits.push_back(hit);
  }

  if (!s->hoverBall.empty()) {
    for (const auto& h2 : s->itemHits) {
      if (h2.id != s->hoverBall) continue;
      for (const auto& m : list) {
        if (m.id != h2.id) continue;
        std::wstring snippet = arke_win::toWide(arke::storyToPlain(m.story).substr(0, 38));
        if (snippet.empty()) snippet = trW(lang, "common.memory_one");
        SIZE tsz = measureText(memDc, s->fSmall, snippet);
        float lw = static_cast<float>(std::min<int>(tsz.cx + 30, 340));
        float lx = std::clamp(h2.x - lw * 0.5f, 12.0f, static_cast<float>(w) - lw - 12.0f);
        float ly = h2.y + h2.r + 12.0f;
        if (ly + 32 > h - 12) ly = h2.y - h2.r - 42.0f;
        fillRound(g, colWithA(p.bg, 240), lx, ly, lw, 32.0f, 16.0f);
        strokeRound(g, colWithA(p.line, 230), 1.0f, lx, ly, lw, 32.0f, 16.0f);
        drawTextGdi(memDc, s->fSmall, p.fg, snippet, rcOf(lx, ly, lw, 32), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        break;
      }
      break;
    }
  }
}

// ---------------------------------------------------------------- cards

void paintCardsView(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  Pal p = s->pal();
  auto list = s->filteredMemories();
  const std::string& lang = s->store->language();
  s->itemHits.clear();
  fillRectGp(g, p.bg, 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h));

  if (list.empty()) {
    s->maxScrollY = 0;
    std::string msg = s->store->memories().empty() ? trS(lang, "mobile.noMemories") : trS(lang, "common.noMatches");
    drawTextAt(memDc, s->fH2, p.muted, arke_win::toWide(msg), 24, h * 0.44f, w - 48, 30, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    return;
  }

  int margin = 24, gap = 16, top = 92, cardH = 292;
  int cols = std::max(1, (w - margin * 2 + gap) / 290);
  int cardW = (w - margin * 2 - gap * (cols - 1)) / cols;
  int rows = (static_cast<int>(list.size()) + cols - 1) / cols;
  int totalH = rows * (cardH + gap) + top + 24;
  s->maxScrollY = std::max(0, totalH - h);
  s->scrollY = std::clamp(s->scrollY, 0, s->maxScrollY);

  std::unordered_map<std::string, arke::MoodDefinition> moodMap;
  for (const auto& md : s->store->allMoods()) moodMap[md.value] = md;

  for (size_t i = 0; i < list.size(); ++i) {
    int col = static_cast<int>(i) % cols;
    int row = static_cast<int>(i) / cols;
    int x = margin + col * (cardW + gap);
    int y = top + row * (cardH + gap) - s->scrollY;
    if (y + cardH < 56 || y > h) continue;
    const auto& m = list[i];
    bool hover = (s->hoverBall == m.id);
    float yy = static_cast<float>(y - (hover ? 3 : 0));
    if (hover) {
      fillRound(g, Gdiplus::Color(52, 0, 0, 0), static_cast<float>(x), yy + 8, static_cast<float>(cardW), static_cast<float>(cardH), 20);
    }
    fillRound(g, p.bg2, static_cast<float>(x), yy, static_cast<float>(cardW), static_cast<float>(cardH), 18);
    strokeRound(g, hover ? colWithA(p.accent, 210) : colWithA(p.line, 210), hover ? 1.6f : 1.0f,
                static_cast<float>(x), yy, static_cast<float>(cardW), static_cast<float>(cardH), 18);

    float ix = x + 6.0f, iy = yy + 6.0f, iw = cardW - 12.0f, ih = 172.0f;
    auto it = s->thumbCache.find(m.id);
    if (it != s->thumbCache.end() && it->second->GetWidth() > 0) {
      drawImageCover(g, it->second.get(), ix, iy, iw, ih, 13.0f);
    } else {
      fillRound(g, mixCol(p.bg2, p.fg, 0.06f), ix, iy, iw, ih, 13.0f);
    }

    std::string badge = m.mood;
    Gdiplus::Color mcol = p.accent;
    if (auto mit = moodMap.find(m.mood); mit != moodMap.end()) {
      badge = mit->second.label;
      mcol = arke_win::toGpColor(mit->second.color);
    }
    std::wstring badgeW = arke_win::toWide(badge);
    SIZE bsz = measureText(memDc, s->fTiny, badgeW);
    float bw = static_cast<float>(bsz.cx + 34);
    fillRound(g, Gdiplus::Color(170, 8, 8, 12), ix + 10, iy + 10, bw, 24.0f, 12.0f);
    fillCircle(g, mcol, ix + 18, iy + 18, 8.0f);
    drawTextGdi(memDc, s->fTiny, Gdiplus::Color(255, 245, 245, 248), badgeW, rcOf(ix + 30, iy + 10, bw - 34, 24), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    std::string plain = arke::storyToPlain(m.story);
    std::replace(plain.begin(), plain.end(), '\n', ' ');
    auto lines = wrapText(memDc, s->fBody, arke_win::toWide(plain), cardW - 30);
    for (int li = 0; li < 2 && li < static_cast<int>(lines.size()); ++li) {
      std::wstring line = lines[li];
      if (li == 1 && lines.size() > 2) {
        while (!line.empty() && measureText(memDc, s->fBody, line + L"\u2026").cx > cardW - 30) line.pop_back();
        line += L"\u2026";
      }
      drawTextAt(memDc, s->fBody, p.fg, line, x + 15.0f, yy + 188.0f + li * 21.0f, cardW - 30.0f, 21.0f, DT_LEFT | DT_SINGLELINE);
    }
    std::wstring date = arke_win::toWide(m.dateAdded.substr(0, 10));
    if (m.location && !m.location->name.empty()) date += L"  \u00B7  " + arke_win::toWide(m.location->name);
    drawTextAt(memDc, s->fTiny, p.muted, date, x + 15.0f, yy + cardH - 32.0f, cardW - 30.0f, 20.0f, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    ItemHit hit{};
    hit.rc = rcOf(static_cast<float>(x), yy, static_cast<float>(cardW), static_cast<float>(cardH));
    hit.x = x + cardW * 0.5f;
    hit.y = yy + cardH * 0.5f;
    hit.id = m.id;
    hit.circular = false;
    s->itemHits.push_back(hit);
  }
  drawScrollbar(g, p, static_cast<float>(w) - 10.0f, 76.0f, static_cast<float>(h - 90), s->scrollY, s->maxScrollY);
}

// ---------------------------------------------------------------- chrome

void paintTopBar(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w) {
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  const float hdr = 64.0f;
  fillRectGp(g, colWithA(p.bg, 222), 0.0f, 0.0f, static_cast<float>(w), hdr);
  drawLineGp(g, colWithA(p.line, 160), 1.0f, 0.0f, hdr - 0.5f, static_cast<float>(w), hdr - 0.5f);

  // centered brand
  if (s->logo) g.DrawImage(s->logo.get(), w * 0.5f - 46.0f, hdr * 0.5f - 11.0f, 22.0f, 22.0f);
  drawTextAt(memDc, s->fBrand, p.fg, L"ARK-E", w * 0.5f - 18.0f, 0.0f, 120.0f, hdr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

  // left segmented view switch
  struct Seg { std::wstring label; int id; bool active; };
  std::vector<Seg> segs = {{trW(lang, "app.view.constellation"), ID_VIEW_CONST, s->page == 1}, {trW(lang, "app.view.cards"), ID_VIEW_CARDS, s->page == 2}};
  float sx = 18.0f, sy = 16.0f, segH = 32.0f;
  std::vector<float> widths;
  float totalW = 6.0f;
  for (const auto& sg : segs) {
    float tw = static_cast<float>(measureText(memDc, s->fSmall, sg.label).cx + 26);
    widths.push_back(tw);
    totalW += tw;
  }
  fillRound(g, colWithA(p.bg2, 200), sx, sy, totalW, segH, 16.0f);
  strokeRound(g, colWithA(p.line, 190), 1.0f, sx, sy, totalW, segH, 16.0f);
  float cxp = sx + 3.0f;
  for (size_t i = 0; i < segs.size(); ++i) {
    const auto& sg = segs[i];
    bool hv = s->hoverId == sg.id;
    if (sg.active) {
      fillRound(g, mixCol(p.bg2, p.accent, 0.30f), cxp, sy + 3.0f, widths[i], segH - 6.0f, 13.0f);
    } else if (hv) {
      fillRound(g, colWithA(p.fg, 18), cxp, sy + 3.0f, widths[i], segH - 6.0f, 13.0f);
    }
    drawTextGdi(memDc, sg.active ? s->fMedium : s->fSmall, sg.active ? p.fg : p.muted, sg.label,
                rcOf(cxp, sy, widths[i], segH), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    addZone(s, cxp, sy, widths[i], segH, sg.id);
    cxp += widths[i];
  }

  // right controls
  float mx = static_cast<float>(w) - 56.0f;
  bool hMenu = (s->hoverId == ID_MENU || s->menuOpen);
  fillRound(g, mixCol(p.bg2, p.fg, hMenu ? 0.16f : 0.06f), mx, 14.0f, 36.0f, 36.0f, 18.0f);
  strokeRound(g, colWithA(hMenu ? p.accent : p.line, 200), 1.0f, mx, 14.0f, 36.0f, 36.0f, 18.0f);
  for (int i = 0; i < 3; ++i) {
    Gdiplus::Pen lp(p.fg, 1.5f);
    lp.SetStartCap(Gdiplus::LineCapRound);
    lp.SetEndCap(Gdiplus::LineCapRound);
    g.DrawLine(&lp, mx + 11.5f, 24.0f + i * 6.5f, mx + 24.5f, 24.0f + i * 6.5f);
  }
  addZone(s, mx, 14.0f, 36.0f, 36.0f, ID_MENU);

  std::wstring addLabel = L"+ " + trW(lang, "common.addMemory");
  float aw = static_cast<float>(measureText(memDc, s->fMedium, addLabel).cx + 36);
  float ax = mx - 10.0f - aw;
  drawButton(s, g, memDc, p, ax, 15.0f, aw, 34.0f, addLabel, ID_ADD, 1);

  std::wstring searchLabel = s->searchOpen ? trW(lang, "common.searchClose") : trW(lang, "common.searchOpen");
  if (s->hasFilter()) searchLabel += L" \x25CF";
  float sw = static_cast<float>(measureText(memDc, s->fSmall, searchLabel).cx + 34);
  float sx2 = ax - 8.0f - sw;
  bool hSearch = (s->hoverId == ID_SEARCH || s->searchOpen);
  drawPill(s, g, memDc, sx2, 15.0f, sw, 34.0f, searchLabel, s->fSmall,
           mixCol(p.bg2, p.fg, hSearch ? 0.12f : 0.05f), colWithA(hSearch ? p.fg : p.line, 190),
           hSearch ? p.fg : p.muted, false, ID_SEARCH);

}

void paintConstellationHint(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  if (s->page != 1 || s->store->memories().empty()) return;
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  std::wstring hint = trW(lang, "landing.dragHint") + L"  \u00B7  " + trW(lang, "atlas.scrollToZoom");
  SIZE hsz = measureText(memDc, s->fTiny, hint);
  float hw = static_cast<float>(hsz.cx + 32);
  bool hover = false;
  (void)hover;
  drawPill(s, g, memDc, 18.0f, static_cast<float>(h - 48), hw, 28.0f, hint, s->fTiny,
           colWithA(p.bg, 200), colWithA(p.line, 190), colWithA(p.muted, 235), false, -1);
  (void)w;
}

void paintSearchPanel(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  (void)h;
  Pal p = s->pal();
  const std::string& lang = s->store->language();

  float pw = static_cast<float>(std::min(540, w - 32));
  float px = (w - pw) * 0.5f;
  float py = 82.0f;
  float ix = px + 16.0f, iy = py + 16.0f, iw = pw - 32.0f, ih = 42.0f;

  struct Chip { std::wstring label; int id; Gdiplus::Color dot; bool hasDot; };
  std::vector<Chip> chips;
  chips.push_back({trW(lang, "constellation.all"), ID_CHIP_ALL, p.fg, false});
  s->moodList = s->store->allMoods();
  for (size_t i = 0; i < s->moodList.size(); ++i) {
    const auto& md = s->moodList[i];
    chips.push_back({arke_win::toWide(md.label), ID_CHIP_BASE + static_cast<int>(i), arke_win::toGpColor(md.color), true});
  }
  struct ChipBox { float x, y, w, h; int id; };
  std::vector<ChipBox> boxes;
  float cx = px + 16.0f, cy = iy + ih + 14.0f;
  float maxX = px + pw - 16.0f;
  for (const auto& c : chips) {
    SIZE sz = measureText(memDc, s->fSmall, c.label);
    float cw = static_cast<float>(sz.cx + (c.hasDot ? 36 : 24));
    if (cx + cw > maxX) { cx = px + 16.0f; cy += 34.0f; }
    boxes.push_back({cx, cy, cw, 28.0f, c.id});
    cx += cw + 6.0f;
  }
  float chipsBottom = cy + 28.0f;
  float panelH = chipsBottom - py + (s->hasFilter() ? 32.0f : 14.0f);

  fillRound(g, Gdiplus::Color(30, 0, 0, 0), px - 4, py + 6, pw + 8, panelH + 6, 22.0f);
  fillRound(g, colWithA(p.bg, 248), px, py, pw, panelH, 20.0f);
  strokeRound(g, colWithA(p.line, 220), 1.0f, px, py, pw, panelH, 20.0f);

  bool focused = (s->focusField == F_SEARCH);
  Gdiplus::Color inFill = p.dark ? mixCol(p.bg2, Gdiplus::Color(255, 255, 255, 255), 0.05f)
                                 : mixCol(p.bg2, Gdiplus::Color(255, 0, 0, 0), 0.04f);
  fillRound(g, inFill, ix, iy, iw, ih, 12.0f);
  strokeRound(g, focused ? colWithA(p.accent, 215) : colWithA(p.line, 200), focused ? 1.5f : 1.0f, ix, iy, iw, ih, 12.0f);
  s->searchInputRc = rcOf(ix, iy, iw, ih);
  addZone(s, ix, iy, iw, ih, ID_SEARCH_INPUT);
  RECT trc = rcOf(ix + 14, iy, iw - 26, ih);
  if (s->searchText.empty()) {
    drawTextGdi(memDc, s->fBody, colWithA(p.muted, 160), trW(lang, "common.search"), trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  } else {
    drawTextGdi(memDc, s->fBody, p.fg, s->searchText, trc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  }
  if (focused && (static_cast<int>(GetTickCount64() / 530) % 2 == 0)) {
    SIZE tsz = measureText(memDc, s->fBody, s->searchText);
    float caretX = std::min(ix + 14.0f + static_cast<float>(tsz.cx) + 2.0f, ix + iw - 12.0f);
    drawLineGp(g, colWithA(p.fg, 220), 1.4f, caretX, iy + 10.0f, caretX, iy + ih - 10.0f);
  }

  for (size_t i = 0; i < chips.size(); ++i) {
    const auto& c = chips[i];
    const auto& box = boxes[i];
    bool active = (c.id == ID_CHIP_ALL) ? (s->filterMood == "all")
                                        : (s->filterMood == s->moodList[static_cast<size_t>(c.id - ID_CHIP_BASE)].value);
    bool hover = (s->hoverId == c.id);
    Gdiplus::Color fill = active ? mixCol(p.bg2, p.accent, 0.32f) : (hover ? mixCol(p.bg2, p.fg, 0.12f) : mixCol(p.bg2, p.fg, 0.05f));
    Gdiplus::Color border = active ? colWithA(p.accent, 190) : colWithA(p.line, 170);
    fillRound(g, fill, box.x, box.y, box.w, box.h, box.h * 0.5f);
    strokeRound(g, border, 1.0f, box.x, box.y, box.w, box.h, box.h * 0.5f);
    float tx = box.x + 12.0f;
    if (c.hasDot) {
      fillCircle(g, c.dot, box.x + 10.0f, box.y + box.h * 0.5f - 3.5f, 7.0f);
      tx = box.x + 23.0f;
    }
    drawTextGdi(memDc, s->fSmall, active ? p.fg : p.muted, c.label, rcOf(tx, box.y, box.x + box.w - 8 - tx, box.h),
                DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    addZone(s, box.x, box.y, box.w, box.h, c.id);
  }

  if (s->hasFilter()) {
    auto filtered = s->filteredMemories();
    std::wstring found = std::to_wstring(filtered.size()) + L" " +
                         trW(lang, filtered.size() == 1 ? "common.memory_one" : "common.memory_other") + L" " +
                         trW(lang, "common.found");
    drawTextAt(memDc, s->fSmall, colWithA(p.muted, 190), found, px + 18.0f, chipsBottom + 4.0f, pw - 36.0f, 24.0f, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  }
}

void paintDrawer(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  float d = std::clamp(s->drawerAnim, 0.0f, 1.0f);
  float ease = 1.0f - (1.0f - d) * (1.0f - d);
  if (ease <= 0.001f) return;

  fillRectGp(g, Gdiplus::Color(static_cast<BYTE>(150 * ease), 0, 0, 0), 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h));
  addZone(s, 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h), ID_MENU_CLOSE);

  float pw = static_cast<float>(std::min(324, w - 40));
  float x0 = static_cast<float>(w) - pw * ease;
  fillRound(g, colWithA(p.bg, 252), x0 - 24.0f, -24.0f, pw + 48.0f, h + 48.0f, 28.0f);
  drawLineGp(g, colWithA(p.line, 200), 1.0f, x0, 0.0f, x0, static_cast<float>(h));

  drawTextAt(memDc, s->fBrand, p.fg, s->langOpen ? trW(lang, "app.language") : trW(lang, "app.menu"), x0 + 22.0f, 16.0f, pw - 80.0f, 26.0f, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
  drawTextAt(memDc, s->fTiny, p.muted, trW(lang, "app.tagline"), x0 + 22.0f, 42.0f, pw - 80.0f, 18.0f, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

  float closeX = x0 + pw - 46.0f;
  bool hClose = (s->hoverId == ID_MENU_CLOSE && false);
  (void)hClose;
  fillRound(g, mixCol(p.bg2, p.fg, 0.06f), closeX, 18.0f, 30.0f, 30.0f, 15.0f);
  strokeRound(g, colWithA(p.line, 220), 1.0f, closeX, 18.0f, 30.0f, 30.0f, 15.0f);
  {
    Gdiplus::Pen xp(p.muted, 1.5f);
    xp.SetStartCap(Gdiplus::LineCapRound);
    xp.SetEndCap(Gdiplus::LineCapRound);
    g.DrawLine(&xp, closeX + 10.0f, 28.0f, closeX + 20.0f, 38.0f);
    g.DrawLine(&xp, closeX + 20.0f, 28.0f, closeX + 10.0f, 38.0f);
  }
  addZone(s, closeX, 18.0f, 30.0f, 30.0f, ID_MENU_CLOSE);
  drawLineGp(g, colWithA(p.line, 170), 1.0f, x0, 62.0f, x0 + pw, 62.0f);

  struct Row { int id; const wchar_t* icon; std::wstring label; bool danger; bool section; };
  std::vector<Row> rows;
  if (s->langOpen) {
    rows.push_back({ID_M_LANG, L"\xE72B", trW(lang, "common.back"), false, false});
    const auto& langs = arke::supportedLanguages();
    for (size_t i = 0; i < langs.size(); ++i) {
      std::wstring label = arke_win::toWide(langs[i].nativeName) + L"  (" + arke_win::toWide(langs[i].shortCode) + L")";
      rows.push_back({ID_LANG_BASE + static_cast<int>(i), L"", label, false, false});
    }
  } else {
    rows.push_back({0, L"", trW(lang, "app.section.navigation"), false, true});
    rows.push_back({ID_M_LANDING, L"\xE72B", trW(lang, "app.backToBlackHole"), false, false});
    rows.push_back({0, L"", trW(lang, "app.section.create"), false, true});
    rows.push_back({ID_M_ADD, L"\xE710", trW(lang, "app.addMemory"), false, false});
    rows.push_back({0, L"", trW(lang, "app.section.archive"), false, true});
    if (!s->store->memories().empty()) rows.push_back({ID_M_EXPORT, L"\xE896", trW(lang, "app.exportArchive"), false, false});
    rows.push_back({ID_M_IMPORT, L"\xE898", trW(lang, "app.importArchive"), false, false});
    rows.push_back({ID_M_SYNC, L"\xE895", trW(lang, "app.sync.menuLabel"), false, false});
    if (!s->store->memories().empty()) rows.push_back({ID_M_RESET, L"\xE7BA", trW(lang, "app.resetArchive"), true, false});
    rows.push_back({0, L"", trW(lang, "app.section.appearance"), false, true});
    rows.push_back({ID_M_THEME, L"\xE790", trW(lang, "app.themeStudio.menuLabel"), false, false});
    std::string code = s->store->language();
    rows.push_back({ID_M_LANG, L"\xE774", trW(lang, "app.language") + L"  \u00B7  " + arke_win::toWide(code), false, false});
    rows.push_back({0, L"", trW(lang, "app.section.system"), false, true});
    rows.push_back({ID_M_OPTIONS, L"\xE713", trW(lang, "atlas.options"), false, false});
    rows.push_back({ID_M_ABOUT, L"\xE946", trW(lang, "app.about.menuLabel"), false, false});
  }

  float y = 74.0f;
  const float maxY = static_cast<float>(h) - 52.0f;
  for (const auto& r : rows) {
    if (y + 20.0f > maxY) break;
    if (r.section) {
      drawTextAt(memDc, s->fTiny, colWithA(p.muted, 170), r.label, x0 + 22.0f, y + 4.0f, pw - 40.0f, 18.0f, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
      y += 26.0f;
      continue;
    }
    const float rowH = 40.0f;
    if (y + rowH > maxY) break;
    bool hover = (s->hoverId == r.id);
    if (hover) fillRound(g, colWithA(p.fg, 22), x0 + 10.0f, y, pw - 20.0f, rowH - 2.0f, 11.0f);
    Gdiplus::Color tc = r.danger ? Gdiplus::Color(255, 248, 140, 140) : p.fg;
    if (!r.icon[0] && r.id >= ID_LANG_BASE) {
      const auto& langs = arke::supportedLanguages();
      size_t idx = static_cast<size_t>(r.id - ID_LANG_BASE);
      bool current = idx < langs.size() && langs[idx].code == s->store->language();
      if (current) tc = p.accent;
    }
    if (r.icon[0])
      drawTextGdi(memDc, s->fIcons, colWithA(tc, 210), r.icon, rcOf(x0 + 16.0f, y, 30.0f, rowH - 2.0f), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    drawTextGdi(memDc, s->fBody, tc, r.label, rcOf(x0 + 52.0f, y, pw - 66.0f, rowH - 2.0f), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    addZone(s, x0 + 8.0f, y, pw - 16.0f, rowH - 2.0f, r.id);
    y += rowH + 2.0f;
  }

  float fy = static_cast<float>(h) - 44.0f;
  drawLineGp(g, colWithA(p.line, 160), 1.0f, x0, fy, x0 + pw, fy);
  drawTextAt(memDc, s->fTiny, colWithA(p.muted, 190), L"ARK-E  \u00B7  v3.0.0", x0 + 22.0f, fy + 8.0f, pw - 40.0f, 24.0f, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

void paintToast(Gdiplus::Graphics& g, HDC memDc, AppState* s, int w, int h) {
  if (s->toastMsg.empty() || GetTickCount64() >= s->toastUntil) return;
  Pal p = s->pal();
  SIZE sz = measureText(memDc, s->fSmall, s->toastMsg);
  float tw = static_cast<float>(std::min<int>(sz.cx + 58, w - 40));
  float tx = (w - tw) * 0.5f;
  float ty = static_cast<float>(h) - 66.0f;
  fillRound(g, Gdiplus::Color(90, 0, 0, 0), tx, ty + 5.0f, tw, 38.0f, 19.0f);
  fillRound(g, colWithA(p.bg, 250), tx, ty, tw, 38.0f, 19.0f);
  strokeRound(g, colWithA(p.line, 230), 1.0f, tx, ty, tw, 38.0f, 19.0f);
  fillCircle(g, p.accent, tx + 14.0f, ty + 15.0f, 8.0f);
  drawTextGdi(memDc, s->fSmall, p.fg, s->toastMsg, rcOf(tx + 30.0f, ty, tw - 44.0f, 38.0f), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

// ---------------------------------------------------------------- modal shells

inline float easeOut(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return 1.0f - (1.0f - t) * (1.0f - t);
}

void modalBackdrop(AppState* s, Gdiplus::Graphics& g, int w, int h) {
  float a = easeOut(s->modalAnim);
  drawBackdrop(g, w, h, static_cast<int>(150 * a));
  addZone(s, 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h), ID_MODAL_BACKDROP);
}

void paintConfirmModal(AppState* s, Gdiplus::Graphics& g, HDC dc, int w, int h);

// ---------------------------------------------------------------- add / edit modal

void paintAddEditModal(AppState* s, Gdiplus::Graphics& g, HDC dc, int w, int h) {
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  float e = easeOut(s->modalAnim);
  float pw = static_cast<float>(std::min(900, w - 64));
  float ph = static_cast<float>(std::min(640, h - 52));
  float px = (w - pw) * 0.5f, py = (h - ph) * 0.5f + (1.0f - e) * 24.0f;
  drawPanel(g, p, px, py, pw, ph);
  drawModalHeader(s, g, dc, p, px, py, pw,
                  trW(lang, s->editExistingId.empty() ? "addMemory.title" : "chaos.editMemory"),
                  trW(lang, "app.tagline"));

  // left: photo well
  float lx = px + 30.0f, ly = py + 86.0f, lw = 320.0f, lh = ph - 86.0f - 86.0f;
  Gdiplus::Image* img = s->editPhotoImg.get();
  bool hasImg = img && img->GetLastStatus() == Gdiplus::Ok && img->GetWidth() > 0;
  bool hovPhoto = s->hoverId == ID_AE_PICK;
  fillRound(g, mixCol(p.bg2, p.fg, hovPhoto ? 0.08f : 0.04f), lx, ly, lw, lh, 18.0f);
  if (hasImg) {
    drawImageCover(g, img, lx, ly, lw, lh, 18.0f);
    fillRound(g, Gdiplus::Color(165, 8, 8, 12), lx + 12.0f, ly + lh - 44.0f, lw - 24.0f, 32.0f, 16.0f);
    drawTextGdi(dc, s->fSmall, Gdiplus::Color(255, 245, 245, 248),
                trW(lang, s->editExistingId.empty() ? "addMemory.changePhoto" : "chaos.changeImageGif"),
                rcOf(lx + 12.0f, ly + lh - 44.0f, lw - 24.0f, 32.0f), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  } else {
    Gdiplus::GraphicsPath gp;
    addRoundRect(gp, lx + 1.5f, ly + 1.5f, lw - 3.0f, lh - 3.0f, 17.0f);
    Gdiplus::Pen pen(colWithA(p.muted, 160), 1.4f);
    pen.SetDashStyle(Gdiplus::DashStyleDash);
    g.DrawPath(&pen, &gp);
    float cx = lx + lw * 0.5f, cy = ly + lh * 0.5f - 18.0f;
    Gdiplus::Pen pl(colWithA(p.accent, 230), 2.0f);
    pl.SetStartCap(Gdiplus::LineCapRound);
    pl.SetEndCap(Gdiplus::LineCapRound);
    g.DrawLine(&pl, cx - 12.0f, cy, cx + 12.0f, cy);
    g.DrawLine(&pl, cx, cy - 12.0f, cx, cy + 12.0f);
    drawTextAt(dc, s->fBody, p.muted, trW(lang, "addMemory.clickToBrowse"), lx + 16.0f, cy + 22.0f, lw - 32.0f, 26.0f, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    drawTextAt(dc, s->fTiny, colWithA(p.muted, 170), trW(lang, "addMemory.formattingHint"), lx + 16.0f, ly + lh - 34.0f, lw - 32.0f, 20.0f, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  }
  addZone(s, lx, ly, lw, lh, ID_AE_PICK);

  // right: fields
  float rx = lx + lw + 28.0f, rw = px + pw - 30.0f - rx;
  float ry = py + 84.0f;
  drawTextAt(dc, s->fTiny, p.muted, trW(lang, "addMemory.yourStory"), rx, ry, rw, 18.0f, DT_LEFT | DT_SINGLELINE);
  drawMultiInput(s, g, dc, p, F_STORY, rx, ry + 20.0f, rw, 112.0f, trW(lang, "addMemory.storyPlaceholder"));
  ry += 20.0f + 112.0f + 12.0f;
  drawTextAt(dc, s->fTiny, p.muted, trW(lang, "addMemoryModal.mood"), rx, ry, rw, 18.0f, DT_LEFT | DT_SINGLELINE);
  ry += 20.0f;

  s->moodList = s->store->allMoods();
  float mx = rx, my = ry;
  const float chipH = 30.0f;
  for (size_t i = 0; i < s->moodList.size(); ++i) {
    const auto& md = s->moodList[i];
    std::wstring lbl = arke_win::toWide(md.label);
    float cw = static_cast<float>(measureText(dc, s->fSmall, lbl).cx + 38);
    if (mx + cw > rx + rw) { mx = rx; my += chipH + 6.0f; }
    bool active = (s->editMoodValue == md.value);
    bool hv = (s->hoverId == ID_AE_MOOD_BASE + static_cast<int>(i));
    Gdiplus::Color fill = active ? mixCol(p.bg2, p.accent, 0.30f) : (hv ? mixCol(p.bg2, p.fg, 0.12f) : mixCol(p.bg2, p.fg, 0.05f));
    fillRound(g, fill, mx, my, cw, chipH, chipH * 0.5f);
    strokeRound(g, active ? colWithA(p.accent, 210) : colWithA(p.line, 180), 1.0f, mx, my, cw, chipH, chipH * 0.5f);
    fillCircle(g, arke_win::toGpColor(md.color), mx + 11.0f, my + chipH * 0.5f - 4.0f, 8.0f);
    drawTextGdi(dc, s->fSmall, active ? p.fg : p.muted, lbl, rcOf(mx + 24.0f, my, cw - 30.0f, chipH), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    addZone(s, mx, my, cw, chipH, ID_AE_MOOD_BASE + static_cast<int>(i));
    mx += cw + 6.0f;
  }
  {
    std::wstring lbl = L"+ " + trW(lang, "chaos.add");
    float cw = static_cast<float>(measureText(dc, s->fSmall, lbl).cx + 26);
    if (mx + cw > rx + rw) { mx = rx; my += chipH + 6.0f; }
    bool hv = (s->hoverId == ID_AE_NEWMOOD);
    fillRound(g, hv ? colWithA(p.fg, 26) : Gdiplus::Color(0, 0, 0, 0), mx, my, cw, chipH, chipH * 0.5f);
    strokeRound(g, colWithA(hv ? p.accent : p.line, 200), 1.0f, mx, my, cw, chipH, chipH * 0.5f);
    drawTextGdi(dc, s->fSmall, hv ? p.fg : p.muted, lbl, rcOf(mx, my, cw, chipH), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    addZone(s, mx, my, cw, chipH, ID_AE_NEWMOOD);
  }
  my += chipH + 8.0f;

  if (s->editNewMoodOpen) {
    float ex = rx;
    drawSingleInput(s, g, dc, p, F_CM_EMOJI, ex, my, 52.0f, 32.0f, L"");
    ex += 60.0f;
    drawSingleInput(s, g, dc, p, F_CM_NAME, ex, my, 168.0f, 32.0f, trW(lang, "chaos.mood"));
    ex += 176.0f;
    static const char* cols[6] = {"#6bc577", "#ef8093", "#8bbde4", "#ecbe83", "#c28bd0", "#38bdf8"};
    for (int i = 0; i < 6; ++i) {
      Gdiplus::Color cc = arke_win::toGpColor(cols[i]);
      bool act = (s->editMoodColor == cols[i]);
      fillCircle(g, cc, ex, my + 10.0f, 18.0f);
      if (act) {
        Gdiplus::Pen rp(p.fg, 1.5f);
        g.DrawEllipse(&rp, ex - 3.0f, my + 7.0f, 24.0f, 24.0f);
      }
      addZone(s, ex - 3.0f, my + 7.0f, 24.0f, 24.0f, ID_AE_CM_COLOR_BASE + i);
      ex += 24.0f;
      (void)cols;
    }
    drawButton(s, g, dc, p, rx + rw - 66.0f, my, 66.0f, 32.0f, trW(lang, "chaos.add"), ID_AE_CM_ADD, 3);
    my += 40.0f;
  }

  ry = my + 4.0f;
  drawTextAt(dc, s->fTiny, p.muted, trW(lang, "addMemory.locationLabel"), rx, ry, rw, 18.0f, DT_LEFT | DT_SINGLELINE);
  drawSingleInput(s, g, dc, p, F_LOCATION, rx, ry + 20.0f, rw, 36.0f, trW(lang, "addMemoryModal.locationPlaceholder"));

  if (!s->editError.empty()) {
    drawTextAt(dc, s->fSmall, Gdiplus::Color(255, 252, 165, 165), s->editError, px + 30.0f, py + ph - 70.0f, pw - 340.0f, 22.0f,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  }
  float by = py + ph - 56.0f;
  drawButton(s, g, dc, p, px + pw - 30.0f - 104.0f, by, 104.0f, 38.0f, trW(lang, "common.cancel"), ID_AE_CANCEL, 0);
  drawButton(s, g, dc, p, px + pw - 30.0f - 104.0f - 10.0f - 136.0f, by, 136.0f, 38.0f,
             trW(lang, s->editExistingId.empty() ? "addMemory.saveMemory" : "chaos.saveChanges"), ID_AE_SAVE, 1);
}

// ---------------------------------------------------------------- detail modal

struct ReplyRow { const arke::Reply* r; int depth; };

void collectReplyRows(const arke::Memory& m, const std::optional<std::string>& pid, int depth, std::vector<ReplyRow>& out) {
  for (const auto& r : m.replies) {
    if (r.parentReplyId != pid) continue;
    out.push_back({&r, depth});
    if (depth < 2) collectReplyRows(m, r.id, depth + 1, out);
  }
}

int replyDepthOf(const arke::Memory& m, const std::string& rid) {
  int depth = 0;
  std::string cur = rid;
  for (int guard = 0; guard < 8; ++guard) {
    const arke::Reply* found = nullptr;
    for (const auto& r : m.replies) if (r.id == cur) { found = &r; break; }
    if (!found || !found->parentReplyId) break;
    cur = *found->parentReplyId;
    depth++;
  }
  return depth;
}

void paintDetailModal(AppState* s, Gdiplus::Graphics& g, HDC dc, int w, int h) {
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  const arke::Memory* mem = s->store->findMemory(s->detailId);
  float e = easeOut(s->modalAnim);
  float pw = static_cast<float>(std::min(1060, w - 64));
  float ph = static_cast<float>(std::min(720, h - 52));
  float px = (w - pw) * 0.5f, py = (h - ph) * 0.5f + (1.0f - e) * 24.0f;
  drawPanel(g, p, px, py, pw, ph);
  std::wstring memTitle = trW(lang, "common.memory_one");
  if (!memTitle.empty()) memTitle[0] = static_cast<wchar_t>(towupper(memTitle[0]));
  drawModalHeader(s, g, dc, p, px, py, pw, memTitle, mem ? arke_win::toWide(mem->dateAdded.substr(0, 10)) : L"");
  if (!mem) return;

  // left column
  float lx = px + 30.0f, ly = py + 86.0f;
  float lw = std::min(380.0f, pw * 0.40f);
  float lh = std::min(300.0f, ph - 86.0f - 170.0f);
  fillRound(g, mixCol(p.bg2, p.fg, 0.04f), lx, ly, lw, lh, 18.0f);
  if (s->detailPhoto) drawImageCover(g, s->detailPhoto.get(), lx, ly, lw, lh, 18.0f);

  Gdiplus::Color moodCol = p.accent;
  std::wstring moodLabel = arke_win::toWide(mem->mood);
  for (const auto& md : s->store->allMoods()) {
    if (md.value == mem->mood) { moodLabel = arke_win::toWide(md.label); moodCol = arke_win::toGpColor(md.color); break; }
  }
  float my2 = ly + lh + 16.0f;
  float mw = static_cast<float>(measureText(dc, s->fSmall, moodLabel).cx + 40);
  fillRound(g, mixCol(p.bg2, moodCol, 0.20f), lx, my2, mw, 30.0f, 15.0f);
  strokeRound(g, colWithA(moodCol, 170), 1.0f, lx, my2, mw, 30.0f, 15.0f);
  fillCircle(g, moodCol, lx + 12.0f, my2 + 11.0f, 8.0f);
  drawTextGdi(dc, s->fSmall, p.fg, moodLabel, rcOf(lx + 25.0f, my2, mw - 32.0f, 30.0f), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  my2 += 42.0f;
  if (mem->location && !mem->location->name.empty()) {
    drawTextAt(dc, s->fSmall, p.muted, arke_win::toWide(mem->location->name), lx, my2, lw, 20.0f, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    my2 += 22.0f;
  }
  std::string viewsTxt = arke::trReplace(lang, "chaos.viewsWithCount", "count", std::to_string(mem->timesViewed));
  drawTextAt(dc, s->fSmall, colWithA(p.muted, 200), arke_win::toWide(viewsTxt), lx, my2, lw, 20.0f, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

  // right column
  float rx = lx + lw + 28.0f, rw = px + pw - 30.0f - rx;
  float ay = py + 80.0f;
  drawButton(s, g, dc, p, rx + rw - 272.0f, ay, 82.0f, 32.0f, trW(lang, "common.edit"), ID_DT_EDIT, 0);
  drawButton(s, g, dc, p, rx + rw - 182.0f, ay, 78.0f, 32.0f, trW(lang, "common.gift"), ID_DT_GIFT, 0);
  drawButton(s, g, dc, p, rx + rw - 96.0f, ay, 96.0f, 32.0f, trW(lang, "common.forget"), ID_DT_FORGET, 2);

  std::string storyPlain = arke::storyToPlain(mem->story);
  drawTextAt(dc, s->fMedium, p.fg, arke_win::toWide(storyPlain), rx, py + 124.0f, rw, 92.0f, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
  drawLineGp(g, colWithA(p.line, 170), 1.0f, rx, py + 226.0f, rx + rw, py + 226.0f);
  drawTextAt(dc, s->fMedium, p.fg, trW(lang, "memory.replies") + L"  (" + std::to_wstring(mem->replies.size()) + L")", rx, py + 238.0f, rw, 22.0f, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

  std::vector<ReplyRow> rows;
  collectReplyRows(*mem, std::nullopt, 0, rows);
  float compTop = py + ph - 30.0f - 118.0f;
  RECT rl = rcOf(rx, py + 266.0f, rw - 8.0f, std::max(40.0f, compTop - 12.0f - (py + 266.0f)));
  s->replyListRect = rl;
  float rlw = static_cast<float>(rl.right - rl.left), rlh = static_cast<float>(rl.bottom - rl.top);
  const float rowH = 62.0f, rowGap = 6.0f;
  int contentH = static_cast<int>(rows.size() * (rowH + rowGap));
  s->replyMaxScroll = std::max(0, contentH - static_cast<int>(rlh));
  s->replyScroll = std::clamp(s->replyScroll, 0, s->replyMaxScroll);

  if (rows.empty()) {
    drawTextAt(dc, s->fSmall, colWithA(p.muted, 180), trW(lang, "memory.noReplies"), rl.left, rl.top, rlw, 40.0f, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  } else {
    int saved = SaveDC(dc);
    IntersectClipRect(dc, rl.left, rl.top, rl.right, rl.bottom);
    Gdiplus::GraphicsState gs = g.Save();
    Gdiplus::RectF clipRc(static_cast<float>(rl.left), static_cast<float>(rl.top), rlw, rlh);
    g.SetClip(clipRc);
    auto miniBtn = [&](float bx, float by, float bw, float ry0, const std::wstring& lbl, int zid, bool danger) {
      bool hv2 = (s->hoverId == zid);
      if (hv2) fillRound(g, colWithA(danger ? Gdiplus::Color(248, 113, 113) : p.fg, danger ? 45 : 28), bx, by, bw, 24.0f, 12.0f);
      drawTextGdi(dc, s->fTiny, danger ? Gdiplus::Color(255, 252, 165, 165) : (hv2 ? p.fg : p.muted), lbl, rcOf(bx, by, bw, 24.0f), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
      if (ry0 >= static_cast<float>(rl.top) && ry0 + rowH <= static_cast<float>(rl.bottom)) addZone(s, bx, by, bw, 24.0f, zid);
    };
    for (size_t i = 0; i < rows.size(); ++i) {
      float y = static_cast<float>(rl.top) + static_cast<float>(i) * (rowH + rowGap) - static_cast<float>(s->replyScroll);
      if (y + rowH < rl.top - 1 || y > rl.bottom + 1) continue;
      const auto& row = rows[i];
      float indent = static_cast<float>(row.depth) * 22.0f;
      float x = static_cast<float>(rl.left) + indent, w2 = rlw - indent - 6.0f;
      bool sel = s->replyTarget && *s->replyTarget == row.r->id;
      fillRound(g, sel ? mixCol(p.bg2, p.accent, 0.16f) : mixCol(p.bg2, p.fg, 0.045f), x, y, w2, rowH, 12.0f);
      strokeRound(g, sel ? colWithA(p.accent, 190) : colWithA(p.line, 170), 1.0f, x, y, w2, rowH, 12.0f);

      std::wstring meta = arke_win::toWide(row.r->timestamp.substr(0, 10));
      if (row.depth > 0) meta = L"\u21B3  " + meta;
      if (!row.r->links.empty()) meta += L"  \u00B7  " + arke_win::toWide(row.r->links[0].url);
      if (!row.r->imagePaths.empty()) meta += L"  \u00B7  +" + std::to_wstring(row.r->imagePaths.size());
      drawTextGdi(dc, s->fTiny, colWithA(p.muted, 210), meta, rcOf(x + 12.0f, y + 6.0f, w2 - 132.0f, 18.0f), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

      std::string plain = arke::storyToPlain(row.r->content);
      std::replace(plain.begin(), plain.end(), '\n', ' ');
      drawTextGdi(dc, s->fSmall, p.fg, arke_win::toWide(plain), rcOf(x + 12.0f, y + 23.0f, w2 - 130.0f, 34.0f), DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);

      float delX = x + w2 - 8.0f - 54.0f;
      miniBtn(delX, y + 19.0f, 54.0f, static_cast<float>(rl.top), trW(lang, "common.delete"), ID_DT_DELREPLY_BASE + static_cast<int>(i), true);
      if (row.depth < 2) {
        miniBtn(delX - 4.0f - 48.0f, y + 19.0f, 48.0f, static_cast<float>(rl.top), trW(lang, "memoryView.reply"), ID_DT_REPLY_BASE + static_cast<int>(i), false);
      }
    }
    g.Restore(gs);
    RestoreDC(dc, saved);
  }
  drawScrollbar(g, p, static_cast<float>(rl.right) + 2.0f, static_cast<float>(rl.top), rlh, s->replyScroll, s->replyMaxScroll);

  // composer
  if (s->replyTarget) {
    std::wstring lbl = arke_win::toWide(arke::trReplace(lang, "chaos.replyToPastSelf", "layer", std::to_string(replyDepthOf(*mem, *s->replyTarget) + 2)));
    drawTextAt(dc, s->fTiny, p.accent, lbl, rx, compTop, rw - 120.0f, 18.0f, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    drawTextAt(dc, s->fTiny, p.muted, trW(lang, "common.cancel"), rx + rw - 70.0f, compTop, 70.0f, 18.0f, DT_RIGHT | DT_SINGLELINE);
    addZone(s, rx + rw - 80.0f, compTop - 2.0f, 80.0f, 22.0f, ID_DT_TARGET_CLEAR);
  } else {
    drawTextAt(dc, s->fTiny, colWithA(p.muted, 200), trW(lang, "memory.replyToSelf"), rx, compTop, rw, 18.0f, DT_LEFT | DT_SINGLELINE);
  }
  drawSingleInput(s, g, dc, p, F_REPLY, rx, compTop + 22.0f, rw - 100.0f, 40.0f, trW(lang, "memoryView.whatWouldYouTell"));
  drawButton(s, g, dc, p, rx + rw - 92.0f, compTop + 22.0f, 92.0f, 40.0f, trW(lang, "memoryView.send"), ID_DT_SEND, 1);
  drawSingleInput(s, g, dc, p, F_REPLY_LINK, rx, compTop + 70.0f, rw * 0.46f, 32.0f, trW(lang, "memoryView.linkPlaceholder"));
  std::wstring attachLbl = trW(lang, "memoryView.photoButton");
  if (!s->replyAttach.empty()) attachLbl += L"  \u00B7  1";
  drawButton(s, g, dc, p, rx + rw * 0.46f + 8.0f, compTop + 70.0f, 104.0f, 32.0f, attachLbl, ID_DT_ATTACH, 3);
}

// ---------------------------------------------------------------- gift modal

void paintGiftModal(AppState* s, Gdiplus::Graphics& g, HDC dc, int w, int h) {
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  float e = easeOut(s->modalAnim);
  float pw = static_cast<float>(std::min(980, w - 48));
  float ph = static_cast<float>(std::min(680, h - 48));
  float px = (w - pw) * 0.5f, py = (h - ph) * 0.5f + (1.0f - e) * 24.0f;
  drawPanel(g, p, px, py, pw, ph);
  drawModalHeader(s, g, dc, p, px, py, pw, trW(lang, "gift.titleFull"), trW(lang, "app.tagline"));

  float lx = px + 30.0f, lw = 360.0f;
  float ly = py + 92.0f;
  drawTextAt(dc, s->fTiny, p.muted, trW(lang, "gift.recipientLabel"), lx, ly, lw, 18.0f, DT_LEFT | DT_SINGLELINE);
  drawSingleInput(s, g, dc, p, F_GIFT_TO, lx, ly + 20.0f, lw, 38.0f, trW(lang, "gift.nameOrBlank"));
  ly += 74.0f;
  drawTextAt(dc, s->fTiny, p.muted, trW(lang, "gift.personalMessage"), lx, ly, lw, 18.0f, DT_LEFT | DT_SINGLELINE);
  drawMultiInput(s, g, dc, p, F_GIFT_MSG, lx, ly + 20.0f, lw, 168.0f, trW(lang, "gift.message"));
  ly += 20.0f + 168.0f + 16.0f;
  drawTextAt(dc, s->fTiny, p.muted, trW(lang, "gift.backgroundStyle"), lx, ly, lw, 18.0f, DT_LEFT | DT_SINGLELINE);
  ly += 22.0f;
  const char* styleKeys[3] = {"gift.styleDark", "gift.styleLight", "gift.styleGradient"};
  float cx = lx;
  for (int i = 0; i < 3; ++i) {
    std::wstring lbl = trW(lang, styleKeys[i]);
    float cw = static_cast<float>(measureText(dc, s->fSmall, lbl).cx + 34);
    bool active = (s->giftStyle == i);
    bool hv = (s->hoverId == ID_GF_STYLE_BASE + i);
    Gdiplus::Color fill = active ? mixCol(p.bg2, p.accent, 0.30f) : (hv ? mixCol(p.bg2, p.fg, 0.12f) : mixCol(p.bg2, p.fg, 0.05f));
    fillRound(g, fill, cx, ly, cw, 32.0f, 16.0f);
    strokeRound(g, active ? colWithA(p.accent, 210) : colWithA(p.line, 180), 1.0f, cx, ly, cw, 32.0f, 16.0f);
    drawTextGdi(dc, s->fSmall, active ? p.fg : p.muted, lbl, rcOf(cx, ly, cw, 32.0f), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    addZone(s, cx, ly, cw, 32.0f, ID_GF_STYLE_BASE + i);
    cx += cw + 8.0f;
  }

  drawButton(s, g, dc, p, lx, py + ph - 56.0f, lw, 38.0f, trW(lang, "gift.download"), ID_GF_SAVE, 1);

  float rxv = lx + lw + 28.0f, rwv = px + pw - 30.0f - rxv;
  float rly = py + 92.0f, rlh = ph - 92.0f - 30.0f - 40.0f;
  fillRound(g, mixCol(p.bg2, p.fg, 0.04f), rxv, rly, rwv, rlh, 18.0f);
  strokeRound(g, colWithA(p.line, 190), 1.0f, rxv, rly, rwv, rlh, 18.0f);
  if (s->giftPreview && s->giftPreview->GetLastStatus() == Gdiplus::Ok && s->giftPreview->GetWidth() > 0) {
    float iw = static_cast<float>(s->giftPreview->GetWidth()), ih = static_cast<float>(s->giftPreview->GetHeight());
    float pad = 18.0f;
    float sc = std::min((rwv - pad * 2) / iw, (rlh - pad * 2) / ih);
    float dw = iw * sc, dh = ih * sc;
    int saved = SaveDC(dc);
    IntersectClipRect(dc, static_cast<int>(rxv + 2), static_cast<int>(rly + 2), static_cast<int>(rxv + rwv - 2), static_cast<int>(rly + rlh - 2));
    g.SetClip(Gdiplus::RectF(rxv + 2, rly + 2, rwv - 4, rlh - 4));
    g.DrawImage(s->giftPreview.get(), rxv + (rwv - dw) * 0.5f, rly + (rlh - dh) * 0.5f, dw, dh);
    g.ResetClip();
    RestoreDC(dc, saved);
  }
}

// ---------------------------------------------------------------- theme studio modal

const char* kPalette[20] = {
    "#000000", "#ffffff", "#f2e8e9", "#b19196", "#ef8093",
    "#f87171", "#fb923c", "#fbbf24", "#a3e635", "#4ade80",
    "#2dd4bf", "#38bdf8", "#60a5fa", "#818cf8", "#a78bfa",
    "#e879f9", "#f472b6", "#43262b", "#3d2227", "#1d1113"};

const char* kMoodColors[6] = {"#6bc577", "#ef8093", "#8bbde4", "#ecbe83", "#c28bd0", "#38bdf8"};

void paintThemeModal(AppState* s, Gdiplus::Graphics& g, HDC dc, int w, int h) {
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  const arke::ThemeConfig& d = s->themeDraft;
  float e = easeOut(s->modalAnim);
  float pw = static_cast<float>(std::min(1120, w - 48));
  float ph = static_cast<float>(std::min(760, h - 48));
  float px = (w - pw) * 0.5f, py = (h - ph) * 0.5f + (1.0f - e) * 24.0f;
  drawPanel(g, p, px, py, pw, ph);
  std::wstring themeSub = arke_win::toWide(arke::trReplace(lang, "app.themeStudio.subtitle", "count", std::to_string(s->store->allThemes().size())));
  drawModalHeader(s, g, dc, p, px, py, pw, trW(lang, "app.themeStudio.title"), themeSub);

  float bodyTop = py + 70.0f;
  float lx = px + 28.0f, lw = std::clamp(pw * 0.36f, 280.0f, 400.0f);
  float rxv = lx + lw + 28.0f, rwv = px + pw - 28.0f - rxv;

  // left: search + filters + list
  drawSingleInput(s, g, dc, p, F_THEME_SEARCH, lx, bodyTop, lw, 36.0f, trW(lang, "app.themeStudio.searchPlaceholder"));
  float fy = bodyTop + 44.0f;
  const char* filterKeys[4] = {"app.themeStudio.filters.all", "app.themeStudio.filters.dark", "app.themeStudio.filters.light", "app.themeStudio.filters.custom"};
  const char* filterVals[4] = {"all", "dark", "light", "custom"};
  float fcx = lx;
  for (int i = 0; i < 4; ++i) {
    std::wstring lbl = trW(lang, filterKeys[i]);
    float cw = static_cast<float>(measureText(dc, s->fSmall, lbl).cx + 20);
    bool active = s->themeFilter == filterVals[i];
    bool hv = s->hoverId == ID_TH_FILTER_BASE + i;
    Gdiplus::Color fill = active ? mixCol(p.bg2, p.accent, 0.30f) : (hv ? mixCol(p.bg2, p.fg, 0.12f) : mixCol(p.bg2, p.fg, 0.05f));
    fillRound(g, fill, fcx, fy, cw, 28.0f, 14.0f);
    strokeRound(g, active ? colWithA(p.accent, 200) : colWithA(p.line, 180), 1.0f, fcx, fy, cw, 28.0f, 14.0f);
    drawTextGdi(dc, s->fSmall, active ? p.fg : p.muted, lbl, rcOf(fcx, fy, cw, 28.0f), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    addZone(s, fcx, fy, cw, 28.0f, ID_TH_FILTER_BASE + i);
    fcx += cw + 5.0f;
  }
  std::wstring newLbl = trW(lang, "app.themeStudio.newTheme");
  float nw = static_cast<float>(measureText(dc, s->fSmall, newLbl).cx + 24);
  drawButton(s, g, dc, p, lx + lw - nw, fy, nw, 28.0f, newLbl, ID_TH_NEW, 1);

  float listTop = fy + 38.0f;
  float listH = std::max(60.0f, py + ph - 26.0f - listTop);
  RECT rl = rcOf(lx, listTop, lw - 8.0f, listH);
  s->themeListRect = rl;
  float rlw = static_cast<float>(rl.right - rl.left), rlh = static_cast<float>(rl.bottom - rl.top);
  const float rowH = 52.0f, rowGap = 6.0f;
  int contentH = static_cast<int>(s->themeVisible.size() * (rowH + rowGap));
  s->themeMaxScroll = std::max(0, contentH - static_cast<int>(rlh));
  s->themeScroll = std::clamp(s->themeScroll, 0, s->themeMaxScroll);

  std::string savedId = s->store->savedTheme().id;
  if (s->themeVisible.empty()) {
    drawTextAt(dc, s->fSmall, colWithA(p.muted, 180), trW(lang, "common.noMatches"), rl.left, rl.top, rlw, 40.0f, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  } else {
    int saved = SaveDC(dc);
    IntersectClipRect(dc, rl.left, rl.top, rl.right, rl.bottom);
    Gdiplus::GraphicsState gs = g.Save();
    g.SetClip(Gdiplus::RectF(static_cast<float>(rl.left), static_cast<float>(rl.top), rlw, rlh));
    for (size_t i = 0; i < s->themeVisible.size(); ++i) {
      const auto& t = s->themeVisible[i];
      float y = static_cast<float>(rl.top) + static_cast<float>(i) * (rowH + rowGap) - static_cast<float>(s->themeScroll);
      if (y + rowH < rl.top - 1 || y > rl.bottom + 1) continue;
      int zid = ID_TH_ROW_BASE + static_cast<int>(i);
      bool hov = (s->hoverId == zid);
      bool selected = (!d.id.empty() && d.id == t.id) || (d.id.empty() && t.id == savedId && t.name == d.name);
      Gdiplus::Color fill = selected ? mixCol(p.bg2, p.accent, 0.18f) : (hov ? mixCol(p.bg2, p.fg, 0.10f) : mixCol(p.bg2, p.fg, 0.04f));
      fillRound(g, fill, static_cast<float>(rl.left), y, rlw, rowH, 12.0f);
      strokeRound(g, selected ? colWithA(p.accent, 200) : colWithA(p.line, 160), selected ? 1.4f : 1.0f, static_cast<float>(rl.left), y, rlw, rowH, 12.0f);

      // swatch
      float swx = static_cast<float>(rl.left) + 10.0f, swy = y + 13.0f;
      fillRound(g, arke_win::toGpColor(t.bg), swx, swy, 44.0f, 26.0f, 8.0f);
      strokeRound(g, colWithA(arke_win::toGpColor(t.line), 230), 1.0f, swx, swy, 44.0f, 26.0f, 8.0f);
      fillRound(g, arke_win::toGpColor(t.bg2), swx + 4.0f, swy + 4.0f, 15.0f, 18.0f, 4.0f);
      fillCircle(g, arke_win::toGpColor(t.accent), swx + 26.0f, swy + 6.0f, 10.0f);
      fillRound(g, arke_win::toGpColor(t.fg), swx + 24.0f, swy + 18.0f, 14.0f, 3.0f, 1.5f);

      drawTextGdi(dc, selected ? s->fMedium : s->fBody, p.fg, arke_win::toWide(t.name),
                  rcOf(static_cast<float>(rl.left) + 64.0f, y + 6.0f, rlw - 80.0f, 20.0f), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
      std::string sub = t.family + "  \u00B7  " + t.variant;
      if (t.id == savedId) sub += "  \u00B7  " + trS(lang, "app.themeStudio.active");
      if (t.isEdited) sub += "  \u00B7  " + trS(lang, "app.themeStudio.edited");
      if (t.isCustom) sub += "  \u00B7  " + trS(lang, "app.themeStudio.custom");
      drawTextGdi(dc, s->fTiny, t.id == savedId ? p.accent : colWithA(p.muted, 210), arke_win::toWide(sub),
                  rcOf(static_cast<float>(rl.left) + 64.0f, y + 26.0f, rlw - 80.0f, 18.0f), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
      if (y >= static_cast<float>(rl.top) && y + rowH <= static_cast<float>(rl.bottom)) addZone(s, static_cast<float>(rl.left), y, rlw, rowH, zid);
    }
    g.Restore(gs);
    RestoreDC(dc, saved);
  }
  drawScrollbar(g, p, static_cast<float>(rl.right) + 2.0f, static_cast<float>(rl.top), rlh, s->themeScroll, s->themeMaxScroll);

  // right: preview
  Gdiplus::Color dbg = arke_win::toGpColor(d.bg), dbg2 = arke_win::toGpColor(d.bg2), dfg = arke_win::toGpColor(d.fg);
  Gdiplus::Color dmuted = arke_win::toGpColor(d.fgMuted), daccent = arke_win::toGpColor(d.accent), dline = arke_win::toGpColor(d.line);
  float prevH = (ph < 620.0f) ? 104.0f : 128.0f;
  fillRound(g, dbg, rxv, bodyTop, rwv, prevH, 16.0f);
  strokeRound(g, colWithA(dline, 230), 1.0f, rxv, bodyTop, rwv, prevH, 16.0f);
  fillRound(g, colWithA(dbg2, 245), rxv + 10.0f, bodyTop + 10.0f, rwv - 20.0f, 20.0f, 10.0f);
  fillCircle(g, daccent, rxv + 17.0f, bodyTop + 15.0f, 10.0f);
  fillRound(g, colWithA(dfg, 200), rxv + 34.0f, bodyTop + 17.0f, 44.0f, 6.0f, 3.0f);
  float orbCy = bodyTop + prevH * 0.56f;
  Gdiplus::Pen curve(colWithA(daccent, 130), 1.5f);
  g.DrawLine(&curve, rxv + rwv * 0.30f, orbCy + 6.0f, rxv + rwv * 0.46f, orbCy - 6.0f);
  drawOrb(g, rxv + rwv * 0.30f, orbCy + 4.0f, 13.0f, daccent, 1.0f, false);
  drawOrb(g, rxv + rwv * 0.46f, orbCy - 6.0f, 9.0f, dmuted, 1.0f, false);
  drawOrb(g, rxv + rwv * 0.38f, orbCy - 22.0f, 6.0f, dfg, 1.0f, false);
  fillRound(g, colWithA(dfg, 190), rxv + 18.0f, bodyTop + prevH - 26.0f, rwv * 0.30f, 7.0f, 3.0f);
  fillRound(g, colWithA(dmuted, 180), rxv + 18.0f, bodyTop + prevH - 14.0f, rwv * 0.20f, 6.0f, 3.0f);
  fillRound(g, dbg2, rxv + rwv - 102.0f, bodyTop + 36.0f, 84.0f, prevH - 48.0f, 10.0f);
  strokeRound(g, colWithA(dline, 200), 1.0f, rxv + rwv - 102.0f, bodyTop + 36.0f, 84.0f, prevH - 48.0f, 10.0f);
  fillRound(g, colWithA(dfg, 190), rxv + rwv - 92.0f, bodyTop + 44.0f, 48.0f, 6.0f, 3.0f);
  fillRound(g, daccent, rxv + rwv - 92.0f, bodyTop + 56.0f, 38.0f, 12.0f, 6.0f);

  // name + variant
  float y = bodyTop + prevH + 10.0f;
  float varW = 124.0f;
  drawTextAt(dc, s->fTiny, p.muted, trW(lang, "app.themeStudio.themeName"), rxv, y, rwv - varW - 8.0f, 16.0f, DT_LEFT | DT_SINGLELINE);
  drawSingleInput(s, g, dc, p, F_THEME_NAME, rxv, y + 18.0f, rwv - varW - 8.0f, 34.0f, trW(lang, "app.themeStudio.themeName"));
  float vx = rxv + rwv - varW, vy = y + 18.0f;
  fillRound(g, mixCol(p.bg2, p.fg, 0.05f), vx, vy, varW, 34.0f, 11.0f);
  strokeRound(g, colWithA(p.line, 200), 1.0f, vx, vy, varW, 34.0f, 11.0f);
  for (int i = 0; i < 2; ++i) {
    bool active = (i == 0) ? (d.variant != "light") : (d.variant == "light");
    bool hv = s->hoverId == ID_TH_VARIANT_BASE + i;
    float hx = vx + 3.0f + i * (varW - 6.0f) * 0.5f;
    float hw = (varW - 6.0f) * 0.5f;
    if (active) fillRound(g, mixCol(p.bg2, p.accent, 0.45f), hx, vy + 3.0f, hw, 28.0f, 8.0f);
    else if (hv) fillRound(g, colWithA(p.fg, 20), hx, vy + 3.0f, hw, 28.0f, 8.0f);
    drawTextGdi(dc, s->fSmall, active ? p.fg : p.muted, trW(lang, i == 0 ? "app.themeStudio.filters.dark" : "app.themeStudio.filters.light"), rcOf(hx, vy + 3.0f, hw, 28.0f), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    addZone(s, hx, vy + 3.0f, hw, 28.0f, ID_TH_VARIANT_BASE + i);
  }

  // tokens
  y += 18.0f + 34.0f + 8.0f;
  const char* tokKeys[6] = {"app.themeStudio.tokens.bg", "app.themeStudio.tokens.bg2", "app.themeStudio.tokens.fg",
                            "app.themeStudio.tokens.fgMuted", "app.themeStudio.tokens.accent", "app.themeStudio.tokens.line"};
  const std::string* tokVals[6] = {&d.bg, &d.bg2, &d.fg, &d.fgMuted, &d.accent, &d.line};
  for (int i = 0; i < 6; ++i) {
    float ty = y + i * 30.0f;
    drawTextAt(dc, s->fSmall, p.muted, trW(lang, tokKeys[i]), rxv, ty, 112.0f, 28.0f, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    float swx = rxv + 112.0f;
    bool palOpen = s->themePalette == i;
    fillRound(g, arke_win::toGpColor(*tokVals[i]), swx, ty + 2.0f, 24.0f, 24.0f, 7.0f);
    strokeRound(g, palOpen ? p.accent : colWithA(p.line, 230), palOpen ? 1.8f : 1.0f, swx, ty + 2.0f, 24.0f, 24.0f, 7.0f);
    addZone(s, swx - 2.0f, ty, 28.0f, 28.0f, ID_TH_SWATCH_BASE + i);
    drawSingleInput(s, g, dc, p, F_TOKEN_BASE + i, swx + 32.0f, ty + 1.0f, 102.0f, 26.0f, L"#000000");
  }
  y += 6 * 30.0f + 4.0f;

  if (s->themePalette >= 0) {
    drawTextAt(dc, s->fTiny, p.muted, trW(lang, "app.themeStudio.palette"), rxv, y, 80.0f, 16.0f, DT_LEFT | DT_SINGLELINE);
    y += 16.0f;
    for (int i = 0; i < 20; ++i) {
      int col = i % 10, row = i / 10;
      float sx2 = rxv + col * 28.0f, sy2 = y + row * 24.0f;
      int zid = ID_TH_PRESET_BASE + i;
      bool hv = s->hoverId == zid;
      fillRound(g, arke_win::toGpColor(kPalette[i]), sx2, sy2, 22.0f, 22.0f, 8.0f);
      strokeRound(g, hv ? p.fg : colWithA(p.line, 230), hv ? 1.8f : 1.0f, sx2, sy2, 22.0f, 22.0f, 8.0f);
      addZone(s, sx2 - 1.0f, sy2 - 1.0f, 24.0f, 24.0f, zid);
    }
  }

  // footer actions
  float by = py + ph - 60.0f;
  bool canDel = d.isCustom || d.isEdited || d.id.empty();
  if (!d.isCustom && !d.id.empty()) {
    for (const auto& pr : arke::mh3njPresets()) {
      if (pr.id == d.id) {
        canDel = d.isEdited || pr.bg != d.bg || pr.bg2 != d.bg2 || pr.fg != d.fg || pr.fgMuted != d.fgMuted ||
                 pr.accent != d.accent || pr.line != d.line || pr.name != d.name;
        break;
      }
    }
  }
  drawButton(s, g, dc, p, rxv, by, 92.0f, 36.0f, trW(lang, "app.themeStudio.duplicate"), ID_TH_DUP, 0);
  drawButton(s, g, dc, p, rxv + 98.0f, by, 104.0f, 36.0f,
             trW(lang, d.isCustom ? "common.delete" : "app.themeStudio.resetDefault"), ID_TH_DELRESET, 2, canDel);
  drawButton(s, g, dc, p, rxv + rwv - 222.0f, by, 82.0f, 36.0f, trW(lang, "common.save"), ID_TH_SAVE, 0);
  drawButton(s, g, dc, p, rxv + rwv - 132.0f, by, 132.0f, 36.0f, trW(lang, "app.themeStudio.applyAndSave"), ID_TH_APPLYSAVE, 1);
}

// ---------------------------------------------------------------- options modal

void paintOptionsModal(AppState* s, Gdiplus::Graphics& g, HDC dc, int w, int h) {
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  float e = easeOut(s->modalAnim);
  float pw = static_cast<float>(std::min(680, w - 48));
  float ph = static_cast<float>(std::min(636, h - 28));
  float px = (w - pw) * 0.5f, py = (h - ph) * 0.5f + (1.0f - e) * 24.0f;
  drawPanel(g, p, px, py, pw, ph);
  drawModalHeader(s, g, dc, p, px, py, pw, trW(lang, "atlas.options"), trW(lang, "app.tagline"));

  float cx = px + 30.0f, cw = pw - 60.0f;
  float y = py + 78.0f;
  drawTextAt(dc, s->fTiny, colWithA(p.muted, 200), trW(lang, "app.language"), cx, y, cw, 16.0f, DT_LEFT | DT_SINGLELINE);
  y += 20.0f;
  const auto& langs = arke::supportedLanguages();
  float tileW = (cw - 2 * 8.0f) / 3.0f;
  const float tileH = 44.0f;
  for (size_t i = 0; i < langs.size(); ++i) {
    int col = static_cast<int>(i) % 3, row = static_cast<int>(i) / 3;
    float tx = cx + col * (tileW + 8.0f), ty = y + row * (tileH + 8.0f);
    int zid = ID_OP_LANG_BASE + static_cast<int>(i);
    bool active = (langs[i].code == lang);
    bool hv = (s->hoverId == zid);
    Gdiplus::Color fill = active ? mixCol(p.bg2, p.accent, 0.22f) : (hv ? mixCol(p.bg2, p.fg, 0.12f) : mixCol(p.bg2, p.fg, 0.05f));
    fillRound(g, fill, tx, ty, tileW, tileH, 12.0f);
    strokeRound(g, active ? colWithA(p.accent, 210) : colWithA(p.line, 180), active ? 1.5f : 1.0f, tx, ty, tileW, tileH, 12.0f);
    drawTextGdi(dc, s->fBody, active ? p.fg : (hv ? p.fg : p.muted), arke_win::toWide(langs[i].nativeName),
                rcOf(tx + 14.0f, ty + 4.0f, tileW - 50.0f, tileH - 8.0f), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    drawTextGdi(dc, s->fTiny, active ? p.accent : colWithA(p.muted, 180), arke_win::toWide(langs[i].shortCode),
                rcOf(tx + tileW - 42.0f, ty, 34.0f, tileH), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    addZone(s, tx, ty, tileW, tileH, zid);
  }
  int langRows = (static_cast<int>(langs.size()) + 2) / 3;
  y += langRows * (tileH + 8.0f) + 6.0f;

  drawTextAt(dc, s->fTiny, colWithA(p.muted, 200), trW(lang, "app.options.startupSection"), cx, y, cw, 16.0f, DT_LEFT | DT_SINGLELINE);
  y += 20.0f;
  auto ss = s->store->startupSettings();
  struct ToggleRow { std::wstring label; bool on; int zid; };
  ToggleRow trs[3] = {{trW(lang, "app.options.runAtStartup"), ss.runAtStartup, ID_OP_TOGGLE_A},
                      {trW(lang, "app.options.runAtStartupInTray"), ss.runAtStartupInTray, ID_OP_TOGGLE_B},
                      {trW(lang, "app.options.closeToTray"), ss.closeToTray, ID_OP_TOGGLE_C}};
  for (int i = 0; i < 3; ++i) {
    float ty = y + i * 40.0f;
    drawTextAt(dc, s->fBody, p.fg, trs[i].label, cx, ty, cw - 60.0f, 34.0f, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    drawSwitch(s, g, p, cx + cw - 44.0f, ty + 6.0f, trs[i].on, trs[i].zid);
  }
  y += 3 * 40.0f + 6.0f;

  drawTextAt(dc, s->fTiny, colWithA(p.muted, 200), trW(lang, "app.options.offlineSection"), cx, y, cw, 16.0f, DT_LEFT | DT_SINGLELINE);
  y += 20.0f;
  float halfW = (cw - 10.0f) * 0.5f;
  drawButton(s, g, dc, p, cx, y, halfW, 36.0f, trW(lang, "app.exportArchive"), ID_OP_EXPORT, 0);
  drawButton(s, g, dc, p, cx + halfW + 10.0f, y, halfW, 36.0f, trW(lang, "app.importArchive"), ID_OP_IMPORT, 0);
  y += 44.0f;
  drawButton(s, g, dc, p, cx, y, cw, 36.0f, trW(lang, "app.resetArchive"), ID_OP_RESET, 2);

  drawButton(s, g, dc, p, px + pw - 30.0f - 104.0f, py + ph - 50.0f, 104.0f, 36.0f, trW(lang, "app.themeStudio.close"), ID_MODAL_CLOSE, 0);
}

// ---------------------------------------------------------------- sync modal

void paintSyncModal(AppState* s, Gdiplus::Graphics& g, HDC dc, int w, int h) {
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  float e = easeOut(s->modalAnim);
  float pw = static_cast<float>(std::min(640, w - 48));
  float ph = static_cast<float>(std::min(660, h - 40));
  float px = (w - pw) * 0.5f, py = (h - ph) * 0.5f + (1.0f - e) * 24.0f;
  drawPanel(g, p, px, py, pw, ph);
  drawModalHeader(s, g, dc, p, px, py, pw, trW(lang, "app.sync.title"), trW(lang, "app.sync.subtitle"));
  float cx = px + 30.0f;
  float cw = pw - 60.0f;
  float y = py + 96.0f;

  drawTextAt(dc, s->fTiny, colWithA(p.muted, 200), trW(lang, "app.sync.thisDevice"), cx, y, cw, 16.0f,
             DT_LEFT | DT_SINGLELINE);
  y += 22.0f;
  bool hosting = s->syncServer.running();
  if (hosting) {
    float lineY = y;
    if (s->syncAddresses.empty()) {
      s->syncAddresses = arke_win::localIPv4Addresses();
    }
    for (const auto& ip : s->syncAddresses) {
      drawTextAt(dc, s->fBody, p.fg, arke_win::toWide("http://" + ip + ":" + std::to_string(s->syncServer.port)),
                 cx, lineY, cw - 20.0f, 24.0f, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
      lineY += 24.0f;
    }
    y = lineY + 2.0f;
    drawTextAt(dc, s->fSmall, p.muted, trW(lang, "app.sync.codeLabel"), cx, y, 150.0f, 30.0f,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    drawTextAt(dc, s->fH1, p.accent, arke_win::toWide(s->syncServer.code), cx + 150.0f, y, cw - 150.0f, 30.0f,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    y += 34.0f;
    drawTextAt(dc, s->fSmall, colWithA(p.muted, 220), trW(lang, "app.sync.hostHint"), cx, y, cw, 36.0f,
               DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
    y += 44.0f;
    drawButton(s, g, dc, p, cx, y, 160.0f, 34.0f, trW(lang, "app.sync.stopSharing"), ID_SY_STOP, 0);
    y += 46.0f;
  } else {
    drawTextAt(dc, s->fSmall, p.muted, trW(lang, "app.sync.notSharing"), cx, y, cw, 24.0f,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    y += 30.0f;
    drawButton(s, g, dc, p, cx, y, 160.0f, 34.0f, trW(lang, "app.sync.startSharing"), ID_SY_START, 0);
    y += 46.0f;
  }

  drawLineGp(g, colWithA(p.line, 180), 1.0f, cx, y, cx + cw, y);
  y += 14.0f;
  drawTextAt(dc, s->fTiny, colWithA(p.muted, 200), trW(lang, "app.sync.anotherDevice"), cx, y, cw, 16.0f,
             DT_LEFT | DT_SINGLELINE);
  y += 22.0f;
  drawSingleInput(s, g, dc, p, F_SYNC_ADDR, cx, y, cw, 36.0f, trW(lang, "app.sync.addressPlaceholder"));
  y += 44.0f;
  drawSingleInput(s, g, dc, p, F_SYNC_CODE, cx, y, cw, 36.0f, trW(lang, "app.sync.codePlaceholder"));
  y += 44.0f;
  drawButton(s, g, dc, p, cx, y, cw, 32.0f,
             trW(lang, "app.sync.smallPhotos") + (s->syncSmallPhotos ? L"  [x]" : L"  [ ]"), ID_SY_QUALITY, 0);
  y += 40.0f;
  if (!s->syncHistory.empty()) {
    std::string when = s->syncHistory.front().lastSyncAt;
    for (auto& ch : when) {
      if (ch == 'T') ch = ' ';
    }
    if (when.size() > 16) when.resize(16);
    std::wstring ls = trW(lang, "app.sync.lastSync") + L": " + arke_win::toWide(when);
    if (!s->syncHistory.front().name.empty()) ls += L" \u00b7 " + arke_win::toWide(s->syncHistory.front().name);
    drawTextAt(dc, s->fSmall, colWithA(p.muted, 220), ls, cx, y, cw, 20.0f,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    y += 24.0f;
  }

  std::wstring statusText;
  Gdiplus::Color statusColor = s->syncStatusError ? Gdiplus::Color(255, 248, 113, 113) : p.accent;
  if (s->syncBusy) {
    statusText = trW(lang, "app.sync.syncing");
  } else if (!s->syncStatus.empty()) {
    if (s->syncStatus == "done") {
      statusText = trW(lang, "app.toasts.syncDone");
    } else if (s->syncStatus == "uptodate") {
      statusText = trW(lang, "app.sync.upToDate");
    } else if (s->syncStatus == "wrong pairing code") {
      statusText = trW(lang, "app.sync.badCode");
    } else {
      statusText = trW(lang, "app.sync.failed") + L": " + arke_win::toWide(s->syncStatus);
    }
  }
  if (!statusText.empty()) {
    drawTextAt(dc, s->fSmall, statusColor, statusText, cx, y, cw, 22.0f,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  }

  drawButton(s, g, dc, p, px + pw - 30.0f - 104.0f, py + ph - 50.0f, 104.0f, 36.0f,
             trW(lang, "app.sync.close"), ID_MODAL_CLOSE, 0);
  drawButton(s, g, dc, p, px + pw - 30.0f - 104.0f - 10.0f - 124.0f, py + ph - 50.0f, 124.0f, 36.0f,
             s->syncBusy ? trW(lang, "app.sync.syncing") : trW(lang, "app.sync.syncNow"), ID_SY_NOW, 1, !s->syncBusy);
}

// ---------------------------------------------------------------- about modal

void paintAboutModal(AppState* s, Gdiplus::Graphics& g, HDC dc, int w, int h) {
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  float e = easeOut(s->modalAnim);
  float pw = static_cast<float>(std::min(600, w - 48));
  float ph = static_cast<float>(std::min(520, h - 40));
  float px = (w - pw) * 0.5f, py = (h - ph) * 0.5f + (1.0f - e) * 24.0f;
  drawPanel(g, p, px, py, pw, ph);
  drawCloseButton(s, g, p, px + pw - 52.0f, py + 22.0f);
  float cx = px + pw * 0.5f;
  if (s->logo) {
    Gdiplus::GraphicsState gs = g.Save();
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.DrawImage(s->logo.get(), cx - 32.0f, py + 30.0f, 64.0f, 64.0f);
    g.Restore(gs);
  }
  drawTextAt(dc, s->fDisplay, p.fg, L"ARK-E", px + 20.0f, py + 96.0f, pw - 40.0f, 40.0f, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  drawTextAt(dc, s->fSmall, p.accent, L"v3.0.0", px + 20.0f, py + 134.0f, pw - 40.0f, 20.0f, DT_CENTER | DT_SINGLELINE);
  drawTextAt(dc, s->fSmall, p.muted, trW(lang, "app.tagline"), px + 20.0f, py + 156.0f, pw - 40.0f, 20.0f, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  drawLineGp(g, colWithA(p.line, 180), 1.0f, px + 32.0f, py + 190.0f, px + pw - 32.0f, py + 190.0f);
  drawTextAt(dc, s->fSmall, p.muted, trW(lang, "app.about.attribution"), px + 40.0f, py + 202.0f, pw - 80.0f, 54.0f,
             DT_CENTER | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
  drawTextAt(dc, s->fSmall, p.muted, trW(lang, "app.about.report"), px + 40.0f, py + 262.0f, pw - 80.0f, 60.0f,
             DT_CENTER | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);

  struct Link { const wchar_t* label; const wchar_t* url; };
  Link links[5] = {{L"mh3n.com", L"https://mh3n.com"}, {L"dahgan.com", L"https://dahgan.com"},
                   {L"parsegan.com", L"https://parsegan.com"}, {L"report@mh3n.com", L"mailto:report@mh3n.com"},
                   {L"github.com/mh3nj/arke-desktop", L"https://github.com/mh3nj/arke-desktop"}};
  float gap = 10.0f;
  float lw2 = (pw - 80.0f - gap) * 0.5f;
  float ly = py + 336.0f;
  for (int i = 0; i < 4; ++i) {
    float lx2 = px + 40.0f + (i % 2) * (lw2 + gap);
    float ly2 = ly + (i / 2) * 44.0f;
    drawButton(s, g, dc, p, lx2, ly2, lw2, 36.0f, links[i].label, ID_AB_LINK_BASE + i, 0);
  }
  drawButton(s, g, dc, p, px + 40.0f, ly + 88.0f, pw - 80.0f, 36.0f, links[4].label, ID_AB_LINK_BASE + 4, 0);
  drawButton(s, g, dc, p, px + pw - 30.0f - 104.0f, py + ph - 48.0f, 104.0f, 36.0f, trW(lang, "app.themeStudio.close"), ID_MODAL_CLOSE, 0);
}

// ---------------------------------------------------------------- confirm modal

void paintConfirmModal(AppState* s, Gdiplus::Graphics& g, HDC dc, int w, int h) {
  if (!s->confirmOpen) return;
  Pal p = s->pal();
  const std::string& lang = s->store->language();
  float a = easeOut(s->confirmAnim);
  drawBackdrop(g, w, h, static_cast<int>(120 * a));
  addZone(s, 0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h), ID_CF_CANCEL);
  float pw = 440.0f, ph = 224.0f;
  float px = (w - pw) * 0.5f, py = (h - ph) * 0.5f + (1.0f - a) * 16.0f;
  drawPanel(g, p, px, py, pw, ph);
  fillCircle(g, colWithA(Gdiplus::Color(248, 113, 113), 40), px + 28.0f, py + 26.0f, 34.0f);
  Gdiplus::Pen ex(Gdiplus::Color(255, 252, 165, 165), 2.0f);
  ex.SetStartCap(Gdiplus::LineCapRound);
  ex.SetEndCap(Gdiplus::LineCapRound);
  g.DrawLine(&ex, px + 45.0f, py + 37.0f, px + 45.0f, py + 48.0f);
  fillCircle(g, Gdiplus::Color(255, 252, 165, 165), px + 43.6f, py + 51.0f, 2.8f);
  drawTextAt(dc, s->fH2, p.fg, s->confirmTitle, px + 74.0f, py + 24.0f, pw - 100.0f, 36.0f, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  drawTextAt(dc, s->fSmall, p.muted, s->confirmMsg, px + 28.0f, py + 74.0f, pw - 56.0f, 78.0f, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
  drawButton(s, g, dc, p, px + pw - 28.0f - 104.0f, py + ph - 54.0f, 104.0f, 36.0f, trW(lang, "common.cancel"), ID_CF_CANCEL, 0);
  std::wstring okLbl = trW(lang, "common.delete");
  if (s->confirmKind == CF_RESET) okLbl = trW(lang, "app.resetArchive");
  else if (s->confirmKind == CF_DEL_THEME && !s->themeDraft.isCustom) okLbl = trW(lang, "common.reset");
  drawButton(s, g, dc, p, px + pw - 28.0f - 104.0f - 8.0f - 118.0f, py + ph - 54.0f, 118.0f, 36.0f, okLbl, ID_CF_OK, 2);
}

// ---------------------------------------------------------------- actions

void reloadDetailPhoto(AppState* s) {
  s->detailPhoto.reset();
  if (const auto* m = s->store->findMemory(s->detailId)) {
    auto img = std::make_unique<Gdiplus::Image>(s->store->resolveMediaPath(m->photoPath).wstring().c_str());
    if (img->GetLastStatus() == Gdiplus::Ok) s->detailPhoto = std::move(img);
  }
}

void closeModal(AppState* s) {
  if (s->modal == M_THEME) {
    s->store->setPreviewTheme(std::nullopt);
    s->refreshTheme();
  }
  if (s->modal == M_SYNC) {
    if (s->syncServer.running()) s->syncServer.stop();
    s->syncAddresses.clear();
    s->syncBusy = false;
  }
  if (s->modal == M_ADDEDIT && s->editFromDetail) {
    s->fields.clear();
    s->focusField = 0;
    s->editError.clear();
    s->editNewPhoto.clear();
    s->modal = M_DETAIL;
    reloadDetailPhoto(s);
    if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
    return;
  }
  s->modal = M_NONE;
  s->confirmOpen = false;
  s->focusField = 0;
  s->fields.clear();
  s->editError.clear();
  s->editNewPhoto.clear();
  s->themePalette = -1;
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

void openAddEdit(AppState* s, const std::string& existingId) {
  s->editExistingId = existingId;
  s->editFromDetail = (!existingId.empty() && s->modal == M_DETAIL && s->detailId == existingId);
  s->editNewPhoto.clear();
  s->editPhotoImg.reset();
  s->editError.clear();
  s->editNewMoodOpen = false;
  s->editMoodColor = "#6bc577";
  s->fields[F_STORY].clear();
  s->fields[F_LOCATION].clear();
  s->fields[F_CM_EMOJI].clear();
  s->fields[F_CM_NAME].clear();
  s->editMoodValue = "quiet-joy";
  if (const auto* m = s->store->findMemory(existingId)) {
    s->fields[F_STORY] = arke_win::toWide(arke::storyToPlain(m->story));
    if (m->location) s->fields[F_LOCATION] = arke_win::toWide(m->location->name);
    if (!m->mood.empty()) s->editMoodValue = m->mood;
    auto img = std::make_unique<Gdiplus::Image>(s->store->resolveMediaPath(m->photoPath).wstring().c_str());
    if (img->GetLastStatus() == Gdiplus::Ok) s->editPhotoImg = std::move(img);
  }
  s->modal = M_ADDEDIT;
  s->modalAnim = std::min(s->modalAnim, 0.35f);
  s->focusField = 0;
  s->confirmOpen = false;
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

void openDetail(AppState* s, const std::string& id) {
  s->detailId = id;
  s->store->incrementViewed(id);
  s->rebuildThumbCache();
  s->fields[F_REPLY].clear();
  s->fields[F_REPLY_LINK].clear();
  s->replyAttach.clear();
  s->replyTarget.reset();
  s->replyScroll = 0;
  reloadDetailPhoto(s);
  s->modal = M_DETAIL;
  s->modalAnim = 0.0f;
  s->focusField = 0;
  s->confirmOpen = false;
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

void regenGiftPreview(AppState* s) {
  const auto* m = s->store->findMemory(s->detailId);
  if (!m) return;
  const char* styles[3] = {"theme", "dark", "light"};
  std::string st = styles[std::clamp(s->giftStyle, 0, 2)];
  s->giftPreview = arke_win::renderGiftBitmap(*m, *s->store, s->fields[F_GIFT_TO], s->fields[F_GIFT_MSG], st);
  s->giftDirty = false;
}

void openGift(AppState* s) {
  const std::string& lang = s->store->language();
  s->fields.clear();
  s->fields[F_GIFT_TO].clear();
  s->fields[F_GIFT_MSG] = trW(lang, "gift.message");
  s->giftStyle = 0;
  s->giftDirty = true;
  regenGiftPreview(s);
  s->modal = M_GIFT;
  s->modalAnim = std::min(s->modalAnim, 0.4f);
  s->focusField = 0;
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

void openOptions(AppState* s) {
  s->fields.clear();
  s->modal = M_OPTIONS;
  s->modalAnim = 0.0f;
  s->focusField = 0;
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

void openAbout(AppState* s) {
  s->fields.clear();
  s->modal = M_ABOUT;
  s->modalAnim = 0.0f;
  s->focusField = 0;
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

void syncThemeFields(AppState* s) {
  s->fields[F_THEME_NAME] = arke_win::toWide(s->themeDraft.name);
  const std::string* vals[6] = {&s->themeDraft.bg, &s->themeDraft.bg2, &s->themeDraft.fg, &s->themeDraft.fgMuted,
                                &s->themeDraft.accent, &s->themeDraft.line};
  for (int i = 0; i < 6; ++i) s->fields[F_TOKEN_BASE + i] = arke_win::toWide(*vals[i]);
}

void applyDraftPreview(AppState* s) {
  s->store->setPreviewTheme(s->themeDraft);
  s->refreshTheme();
}

void rebuildThemeVisible(AppState* s) {
  s->themeVisible.clear();
  std::string q = arke_win::toUtf8(s->fields[F_THEME_SEARCH]);
  std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  for (const auto& t : s->store->allThemes()) {
    if (s->themeFilter == "dark" && t.variant != "dark") continue;
    if (s->themeFilter == "light" && t.variant != "light") continue;
    if (s->themeFilter == "custom" && !t.isCustom && !t.isEdited) continue;
    if (!q.empty()) {
      std::string n = t.name + " " + t.family;
      std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      if (n.find(q) == std::string::npos) continue;
    }
    s->themeVisible.push_back(t);
  }
  s->themeScroll = 0;
}

void loadThemeDraft(AppState* s, const arke::ThemeConfig& t) {
  s->themeDraft = t;
  syncThemeFields(s);
  s->themePalette = -1;
  applyDraftPreview(s);
}

void openTheme(AppState* s) {
  s->fields.clear();
  s->themeDraft = s->store->activeTheme();
  s->themeFilter = "all";
  s->themePalette = -1;
  s->themeScroll = 0;
  syncThemeFields(s);
  rebuildThemeVisible(s);
  s->modal = M_THEME;
  s->modalAnim = 0.0f;
  s->focusField = 0;
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

void setToken(AppState* s, int idx, const std::string& v) {
  switch (idx) {
    case 0: s->themeDraft.bg = v; break;
    case 1: s->themeDraft.bg2 = v; break;
    case 2: s->themeDraft.fg = v; break;
    case 3: s->themeDraft.fgMuted = v; break;
    case 4: s->themeDraft.accent = v; break;
    case 5: s->themeDraft.line = v; break;
    default: break;
  }
}

void onFieldEdited(AppState* s) {
  if (s->focusField >= F_TOKEN_BASE && s->focusField < F_TOKEN_BASE + 6) {
    int idx = s->focusField - F_TOKEN_BASE;
    std::string v = arke_win::toUtf8(s->fields[s->focusField]);
    if (arke::isValidHex(v)) {
      std::string nv = arke::normalizeHex(v, "#000000");
      setToken(s, idx, nv);
      applyDraftPreview(s);
    }
  } else if (s->focusField == F_THEME_NAME) {
    s->themeDraft.name = arke_win::toUtf8(s->fields[F_THEME_NAME]);
  } else if (s->focusField == F_GIFT_TO || s->focusField == F_GIFT_MSG) {
    s->giftDirty = true;
    regenGiftPreview(s);
    if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
  }
}

void saveAddEdit(AppState* s) {
  const std::string& lang = s->store->language();
  std::string story = arke_win::toUtf8(s->fields[F_STORY]);
  std::string loc = arke_win::toUtf8(s->fields[F_LOCATION]);
  if (s->editExistingId.empty() && s->editNewPhoto.empty()) {
    s->editError = trW(lang, "addMemory.photoRequired");
    if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
    return;
  }
  if (story.empty()) {
    s->editError = trW(lang, "addMemory.storyRequired");
    if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
    return;
  }
  try {
    if (s->editExistingId.empty()) {
      s->store->addMemoryFromFile(s->editNewPhoto, story, s->editMoodValue, loc);
      s->showToast(trS(lang, "app.toasts.memorySaved"));
    } else {
      s->store->updateMemory(s->editExistingId, story, s->editMoodValue, loc, s->editNewPhoto);
      s->showToast(trS(lang, "app.toasts.memoryUpdated"));
    }
  } catch (const std::exception& e) {
    s->editError = arke_win::toWide(e.what());
    if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
    return;
  }
  bool backToDetail = s->editFromDetail;
  s->editFromDetail = false;
  s->rebuildThumbCache();
  s->fields.clear();
  s->focusField = 0;
  s->editError.clear();
  s->editNewPhoto.clear();
  s->editExistingId.clear();
  if (backToDetail) {
    s->modal = M_DETAIL;
    reloadDetailPhoto(s);
  } else {
    s->modal = M_NONE;
  }
  s->refreshTheme();
}

void sendReply(AppState* s) {
  if (!s->store->findMemory(s->detailId)) return;
  std::string txt = arke_win::toUtf8(s->fields[F_REPLY]);
  std::string link = arke_win::toUtf8(s->fields[F_REPLY_LINK]);
  if (txt.empty() && link.empty() && s->replyAttach.empty()) return;
  std::vector<arke::fs::path> imgs;
  if (!s->replyAttach.empty()) imgs.push_back(s->replyAttach);
  std::vector<std::string> links;
  if (!link.empty()) links.push_back(link);
  s->store->addReply(s->detailId, txt, s->replyTarget, imgs, links);
  s->fields[F_REPLY].clear();
  s->fields[F_REPLY_LINK].clear();
  s->replyAttach.clear();
  s->replyTarget.reset();
  s->replyScroll = 1000000;
  s->showToast(trS(s->store->language(), "app.toasts.replyAdded"));
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

void requestConfirm(AppState* s, ConfirmKind kind, const std::wstring& title, const std::wstring& msg,
                    const std::string& arg = "") {
  s->confirmOpen = true;
  s->confirmKind = kind;
  s->confirmTitle = title;
  s->confirmMsg = msg;
  s->confirmArg = arg;
  s->confirmAnim = std::min(s->confirmAnim, 0.3f);
  s->focusField = 0;
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

void executeConfirm(AppState* s) {
  const std::string lang = s->store->language();
  s->confirmOpen = false;
  switch (s->confirmKind) {
    case CF_RESET:
      s->store->resetArchive();
      s->rebuildThumbCache();
      s->refreshTheme();
      break;
    case CF_DEL_MEMORY: {
      std::string target = s->confirmArg;
      s->store->deleteMemory(target);
      s->rebuildThumbCache();
      s->refreshTheme();
      if (s->modal == M_DETAIL && s->detailId == target) {
        s->modal = M_NONE;
        s->focusField = 0;
        s->fields.clear();
        s->detailPhoto.reset();
      }
      s->showToast(trS(lang, "app.toasts.memoryForgotten"));
      break;
    }
    case CF_DEL_REPLY:
      s->store->deleteReply(s->detailId, s->confirmArg);
      if (s->replyTarget && *s->replyTarget == s->confirmArg) s->replyTarget.reset();
      s->showToast(trS(lang, "app.toasts.replyDeleted"));
      break;
    case CF_DEL_THEME: {
      bool wasCustom = s->themeDraft.isCustom;
      s->store->deleteOrResetTheme(s->confirmArg);
      s->store->setPreviewTheme(std::nullopt);
      s->themeDraft = s->store->savedTheme();
      syncThemeFields(s);
      s->themePalette = -1;
      applyDraftPreview(s);
      rebuildThemeVisible(s);
      s->showToast(trS(lang, wasCustom ? "app.themeStudio.deletedToast" : "app.themeStudio.resetToast"));
      break;
    }
    default:
      break;
  }
  s->confirmKind = CF_NONE;
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

void doExport(AppState* s, HWND hwnd) {
  const std::string lang = s->store->language();
  auto dst = arke_win::saveFileDialog(hwnd, L"arke-archive.arke", L"ARK-E Archive (*.arke;*.zip)\0*.arke;*.zip\0", L"arke");
  if (dst.empty()) return;
  try {
    s->store->exportArchiveZip(arke::fs::path(dst));
    s->showToast(trS(lang, "app.toasts.archiveExported"));
  } catch (const std::exception& e) {
    s->showToast(e.what());
  }
}

void doImport(AppState* s, HWND hwnd) {
  const std::string lang = s->store->language();
  auto src = arke_win::openZipDialog(hwnd);
  if (src.empty()) return;
  try {
    s->store->importArchiveZip(arke::fs::path(src));
    s->rebuildThumbCache();
    s->refreshTheme();
    s->showToast(trS(lang, "app.toasts.archiveImported"));
  } catch (const std::exception& e) {
    s->showToast(e.what());
  }
}

void startDesktopSyncHost(AppState* s) {
  if (s->syncServer.running()) return;
  if (!s->hwnd) return;
  if (s->syncServer.start(s->hwnd)) {
    s->syncAddresses = arke_win::localIPv4Addresses();
    s->syncStatus.clear();
    s->syncStatusError = false;
  } else {
    s->syncStatus = "cannot start sharing";
    s->syncStatusError = true;
  }
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

void stopDesktopSyncHost(AppState* s) {
  if (s->syncServer.running()) s->syncServer.stop();
  s->syncAddresses.clear();
  s->syncBusy = false;
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

std::string syncCleanField(std::string v) {
  for (auto& ch : v) {
    if (ch == '\t' || ch == '\n' || ch == '\r') ch = ' ';
  }
  return v;
}

std::string syncTrim(std::string v) {
  size_t a = v.find_first_not_of(" \t\r\n");
  size_t b = v.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? "" : v.substr(a, b - a + 1);
}

std::string syncCanonical(const std::string& raw) {
  auto pa = arke_win::parseSyncAddress(raw);
  if (pa.host.empty()) return "";
  return pa.host + ":" + std::to_string(pa.port);
}

void loadSyncHistory(AppState* s) {
  if (s->syncHistoryLoaded) return;
  s->syncHistoryLoaded = true;
  s->syncHistory.clear();
  std::ifstream in(s->store->dataRoot() / "sync_history.txt");
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::vector<std::string> p;
    size_t st = 0;
    for (size_t i = 0; i <= line.size(); ++i) {
      if (i == line.size() || line[i] == '\t') {
        p.push_back(line.substr(st, i - st));
        st = i + 1;
      }
    }
    if (p.size() < 6 || p[0].empty()) continue;
    SyncRecord rec;
    rec.address = p[0];
    rec.code = p[1];
    rec.name = p[2];
    rec.stamp = p[3];
    try {
      rec.count = std::stoi(p[4]);
    } catch (...) {
      rec.count = 0;
    }
    rec.lastSyncAt = p[5];
    s->syncHistory.push_back(rec);
  }
}

void saveSyncHistory(AppState* s) {
  std::ofstream out(s->store->dataRoot() / "sync_history.txt", std::ios::binary | std::ios::trunc);
  if (!out) return;
  int n = 0;
  for (const auto& r : s->syncHistory) {
    if (n++ >= 8) break;
    out << syncCleanField(r.address) << "\t" << syncCleanField(r.code) << "\t" << syncCleanField(r.name) << "\t"
        << syncCleanField(r.stamp) << "\t" << r.count << "\t" << syncCleanField(r.lastSyncAt) << "\n";
  }
}

void openSync(AppState* s) {
  s->fields.clear();
  s->syncStatus.clear();
  s->syncStatusError = false;
  s->syncBusy = false;
  s->modal = M_SYNC;
  s->modalAnim = 0.0f;
  s->focusField = 0;
  s->confirmOpen = false;
  loadSyncHistory(s);
  if (!s->syncHistory.empty()) {
    s->fields[F_SYNC_ADDR] = arke_win::toWide(s->syncHistory.front().address);
    s->fields[F_SYNC_CODE] = arke_win::toWide(s->syncHistory.front().code);
  }
  startDesktopSyncHost(s);
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
  HWND hwnd = s->hwnd;
  if (hwnd) {
    std::thread([hwnd]() {
      auto hosts = arke_win::discoverSyncHosts();
      if (hosts.empty()) return;
      auto* p = new std::vector<arke_win::DiscoveredHost>(std::move(hosts));
      if (!PostMessageW(hwnd, arke_win::WM_ARKE_SYNC_FOUND, 0, reinterpret_cast<LPARAM>(p))) delete p;
    }).detach();
  }
}

void startDesktopSyncNow(AppState* s) {
  if (s->syncBusy) return;
  std::string addr = syncTrim(arke_win::toUtf8(s->fields[F_SYNC_ADDR]));
  std::string code = syncTrim(arke_win::toUtf8(s->fields[F_SYNC_CODE]));
  if (addr.empty() || code.empty()) {
    s->syncStatus = "pairing code is empty";
    s->syncStatusError = true;
    if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
    return;
  }
  loadSyncHistory(s);
  std::string canonical = syncCanonical(addr);
  std::string knownStamp;
  std::string knownCode;
  for (const auto& r : s->syncHistory) {
    if (r.address == canonical) {
      knownStamp = r.stamp;
      knownCode = r.code;
      break;
    }
  }
  s->syncBusy = true;
  s->syncStatus.clear();
  s->syncStatusError = false;
  HWND hwnd = s->hwnd;
  if (hwnd) InvalidateRect(hwnd, nullptr, FALSE);
  std::thread([hwnd, addr, code, knownStamp, knownCode]() {
    auto outcome = arke_win::runTwoWaySync(hwnd, addr, code, knownStamp, knownCode);
    auto* msg = new arke_win::SyncOutcome(std::move(outcome));
    if (hwnd) PostMessageW(hwnd, arke_win::WM_ARKE_SYNC_STATUS, 0, reinterpret_cast<LPARAM>(msg));
    else delete msg;
  }).detach();
}

void handleZone(AppState* s, int id, HWND hwnd) {
  const std::string lang = s->store->language();
  if (id >= ID_LANG_BASE && id < ID_LANG_BASE + 32) {
    const auto& langs = arke::supportedLanguages();
    size_t idx = static_cast<size_t>(id - ID_LANG_BASE);
    if (idx < langs.size()) {
      s->store->setLanguage(langs[idx].code);
      s->langOpen = false;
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
  if (s->modal == M_ADDEDIT && id >= ID_AE_MOOD_BASE && id < ID_AE_MOOD_BASE + 16) {
    size_t idx = static_cast<size_t>(id - ID_AE_MOOD_BASE);
    if (idx < s->moodList.size()) {
      s->editMoodValue = s->moodList[idx].value;
      s->editError.clear();
      InvalidateRect(hwnd, nullptr, FALSE);
    }
    return;
  }
  if (s->modal == M_ADDEDIT && id >= ID_AE_CM_COLOR_BASE && id < ID_AE_CM_COLOR_BASE + 6) {
    s->editMoodColor = kMoodColors[id - ID_AE_CM_COLOR_BASE];
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (s->modal == M_DETAIL && id >= ID_DT_REPLY_BASE && id < ID_DT_DELREPLY_BASE) {
    size_t idx = static_cast<size_t>(id - ID_DT_REPLY_BASE);
    if (const auto* m = s->store->findMemory(s->detailId)) {
      std::vector<ReplyRow> rows;
      collectReplyRows(*m, std::nullopt, 0, rows);
      if (idx < rows.size() && rows[idx].depth < 2) {
        s->replyTarget = rows[idx].r->id;
        s->focusField = F_REPLY;
      }
    }
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }
  if (s->modal == M_DETAIL && id >= ID_DT_DELREPLY_BASE && id < ID_DT_DELREPLY_BASE + 40) {
    size_t idx = static_cast<size_t>(id - ID_DT_DELREPLY_BASE);
    if (const auto* m = s->store->findMemory(s->detailId)) {
      std::vector<ReplyRow> rows;
      collectReplyRows(*m, std::nullopt, 0, rows);
      if (idx < rows.size()) {
        requestConfirm(s, CF_DEL_REPLY, trW(lang, "chaos.deleteReply"), trW(lang, "memory.deleteConfirmMessage"), rows[idx].r->id);
        return;
      }
    }
    return;
  }
  if (s->modal == M_THEME) {
    if (id >= ID_TH_FILTER_BASE && id < ID_TH_FILTER_BASE + 4) {
      const char* vals[4] = {"all", "dark", "light", "custom"};
      s->themeFilter = vals[id - ID_TH_FILTER_BASE];
      rebuildThemeVisible(s);
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }
    if (id >= ID_TH_ROW_BASE && id < ID_TH_ROW_BASE + 40) {
      size_t idx = static_cast<size_t>(id - ID_TH_ROW_BASE);
      if (idx < s->themeVisible.size()) {
        loadThemeDraft(s, s->themeVisible[idx]);
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return;
    }
    if (id >= ID_TH_VARIANT_BASE && id < ID_TH_VARIANT_BASE + 2) {
      s->themeDraft.variant = (id == ID_TH_VARIANT_BASE) ? "dark" : "light";
      applyDraftPreview(s);
      return;
    }
    if (id >= ID_TH_SWATCH_BASE && id < ID_TH_SWATCH_BASE + 6) {
      int idx = id - ID_TH_SWATCH_BASE;
      s->themePalette = (s->themePalette == idx) ? -1 : idx;
      InvalidateRect(hwnd, nullptr, FALSE);
      return;
    }
    if (id >= ID_TH_PRESET_BASE && id < ID_TH_PRESET_BASE + 20) {
      int idx = id - ID_TH_PRESET_BASE;
      if (s->themePalette >= 0 && s->themePalette < 6) {
        std::string hex = kPalette[idx];
        setToken(s, s->themePalette, hex);
        s->fields[F_TOKEN_BASE + s->themePalette] = arke_win::toWide(hex);
        applyDraftPreview(s);
      }
      return;
    }
  }
  if (s->modal == M_OPTIONS && id >= ID_OP_LANG_BASE && id < ID_OP_LANG_BASE + 32) {
    const auto& langs = arke::supportedLanguages();
    size_t idx = static_cast<size_t>(id - ID_OP_LANG_BASE);
    if (idx < langs.size()) {
      s->store->setLanguage(langs[idx].code);
      s->refreshTheme();
    }
    return;
  }
  if (s->modal == M_ABOUT && id >= ID_AB_LINK_BASE && id < ID_AB_LINK_BASE + 5) {
    const wchar_t* urls[5] = {L"https://mh3n.com", L"https://dahgan.com", L"https://parsegan.com",
                              L"mailto:report@mh3n.com", L"https://github.com/mh3nj/arke-desktop"};
    ShellExecuteW(nullptr, L"open", urls[id - ID_AB_LINK_BASE], nullptr, nullptr, SW_SHOWNORMAL);
    return;
  }
  if (s->modal == M_GIFT && id >= ID_GF_STYLE_BASE && id < ID_GF_STYLE_BASE + 3) {
    s->giftStyle = id - ID_GF_STYLE_BASE;
    s->giftDirty = true;
    InvalidateRect(hwnd, nullptr, FALSE);
    return;
  }

  switch (id) {
    case ID_ENTER:
      s->page = 1;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_VIEW_CONST:
      s->page = 1;
      s->scrollY = 0;
      s->hoverBall.clear();
      InvalidateRect(hwnd, nullptr, TRUE);
      break;
    case ID_VIEW_CARDS:
      s->page = 2;
      s->scrollY = 0;
      s->hoverBall.clear();
      InvalidateRect(hwnd, nullptr, TRUE);
      break;
    case ID_ADD:
    case ID_M_ADD:
      s->menuOpen = false;
      s->langOpen = false;
      openAddEdit(s, "");
      break;
    case ID_SEARCH:
      s->searchOpen = !s->searchOpen;
      if (s->searchOpen) {
        s->focusField = F_SEARCH;
      } else {
        if (s->focusField == F_SEARCH) s->focusField = 0;
        s->searchText.clear();
        s->filterMood = "all";
        s->hoverBall.clear();
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_SEARCH_INPUT:
      s->focusField = F_SEARCH;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_MENU:
      s->menuOpen = true;
      s->langOpen = false;
      s->focusField = 0;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_MENU_CLOSE:
      s->menuOpen = false;
      s->langOpen = false;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_M_EXPORT:
      s->menuOpen = false;
      doExport(s, hwnd);
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_M_IMPORT:
      s->menuOpen = false;
      doImport(s, hwnd);
      break;
    case ID_M_SYNC:
      s->menuOpen = false;
      s->langOpen = false;
      openSync(s);
      break;
    case ID_SY_START:
      startDesktopSyncHost(s);
      break;
    case ID_SY_STOP:
      stopDesktopSyncHost(s);
      break;
    case ID_SY_NOW:
      startDesktopSyncNow(s);
      break;
    case ID_SY_QUALITY:
      s->syncSmallPhotos = !s->syncSmallPhotos;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_M_THEME:
      s->menuOpen = false;
      s->langOpen = false;
      openTheme(s);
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
      s->langOpen = false;
      openOptions(s);
      break;
    case ID_M_RESET:
      s->menuOpen = false;
      requestConfirm(s, CF_RESET, trW(lang, "app.resetArchive"), trW(lang, "app.confirmResetArchive"));
      break;
    case ID_M_ABOUT:
      s->menuOpen = false;
      s->langOpen = false;
      openAbout(s);
      break;
    case ID_TRAY_ADD:
      ShowWindow(hwnd, SW_SHOW);
      SetForegroundWindow(hwnd);
      openAddEdit(s, "");
      break;
    case ID_MODAL_BACKDROP:
      if (s->confirmOpen) {
        s->confirmOpen = false;
        s->confirmKind = CF_NONE;
        InvalidateRect(hwnd, nullptr, FALSE);
      } else if (s->modal != M_NONE) {
        closeModal(s);
      }
      break;
    case ID_MODAL_CLOSE:
      if (s->confirmOpen) {
        s->confirmOpen = false;
        InvalidateRect(hwnd, nullptr, FALSE);
      } else {
        closeModal(s);
      }
      break;
    case ID_AE_PICK: {
      auto pth = arke_win::openImageDialog(hwnd);
      if (!pth.empty()) {
        s->editNewPhoto = arke::fs::path(pth);
        auto img = std::make_unique<Gdiplus::Image>(pth.c_str());
        if (img->GetLastStatus() == Gdiplus::Ok) s->editPhotoImg = std::move(img);
        s->editError.clear();
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      break;
    }
    case ID_AE_SAVE:
      saveAddEdit(s);
      break;
    case ID_AE_CANCEL:
      closeModal(s);
      break;
    case ID_AE_NEWMOOD:
      s->editNewMoodOpen = !s->editNewMoodOpen;
      s->focusField = s->editNewMoodOpen ? F_CM_EMOJI : 0;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_AE_CM_ADD: {
      std::string label = arke_win::toUtf8(s->fields[F_CM_NAME]);
      while (!label.empty() && std::isspace(static_cast<unsigned char>(label.front()))) label.erase(label.begin());
      while (!label.empty() && std::isspace(static_cast<unsigned char>(label.back()))) label.pop_back();
      if (!label.empty()) {
        std::string emoji = arke_win::toUtf8(s->fields[F_CM_EMOJI]);
        auto md = s->store->addCustomMood(label, emoji, s->editMoodColor);
        s->editMoodValue = md.value;
        s->fields[F_CM_NAME].clear();
        s->fields[F_CM_EMOJI].clear();
        s->editNewMoodOpen = false;
        s->focusField = 0;
        s->refreshTheme();
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    }
    case ID_DT_EDIT:
      if (!s->detailId.empty()) openAddEdit(s, s->detailId);
      break;
    case ID_DT_GIFT:
      openGift(s);
      break;
    case ID_DT_FORGET:
      requestConfirm(s, CF_DEL_MEMORY, trW(lang, "memory.deleteConfirm"), trW(lang, "memory.deleteConfirmMessage"), s->detailId);
      break;
    case ID_DT_SEND:
      sendReply(s);
      break;
    case ID_DT_ATTACH: {
      auto pth = arke_win::openImageDialog(hwnd);
      if (!pth.empty()) {
        s->replyAttach = arke::fs::path(pth);
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      break;
    }
    case ID_DT_TARGET_CLEAR:
      s->replyTarget.reset();
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_GF_SAVE:
      regenGiftPreview(s);
      if (s->giftPreview) {
        auto dst = arke_win::saveFileDialog(hwnd, L"arke-gift.png", L"PNG Image (*.png)\0*.png\0", L"png");
        if (!dst.empty() && arke_win::saveBitmapPng(*s->giftPreview, dst)) {
          s->showToast(trS(lang, "app.toasts.giftGenerated"));
        }
      }
      break;
    case ID_TH_NEW: {
      arke::ThemeConfig t = s->themeDraft;
      t.id.clear();
      t.name = "New Theme";
      t.family = "Custom";
      t.isCustom = true;
      t.isEdited = false;
      loadThemeDraft(s, t);
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    }
    case ID_TH_DUP: {
      arke::ThemeConfig t = s->themeDraft;
      t.id.clear();
      t.name += " Copy";
      t.family = "Custom";
      t.isCustom = true;
      t.isEdited = false;
      loadThemeDraft(s, t);
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    }
    case ID_TH_SAVE: {
      arke::ThemeConfig t = s->themeDraft;
      t = s->store->saveThemeToCatalog(t);
      s->themeDraft = t;
      syncThemeFields(s);
      s->store->setPreviewTheme(s->themeDraft);
      rebuildThemeVisible(s);
      s->refreshTheme();
      s->showToast(trS(lang, "app.themeStudio.savedToast"));
      break;
    }
    case ID_TH_APPLYSAVE: {
      arke::ThemeConfig t = s->themeDraft;
      t = s->store->saveThemeToCatalog(t);
      s->store->applyAndSaveTheme(t);
      s->refreshTheme();
      s->showToast(trS(lang, "app.themeStudio.appliedAndSavedToast"));
      closeModal(s);
      break;
    }
    case ID_TH_DELRESET: {
      if (s->themeDraft.id.empty()) {
        loadThemeDraft(s, s->store->savedTheme());
        InvalidateRect(hwnd, nullptr, FALSE);
        break;
      }
      requestConfirm(s, CF_DEL_THEME,
                     trW(lang, s->themeDraft.isCustom ? "common.delete" : "app.themeStudio.resetDefault"),
                     trW(lang, "memory.deleteConfirmMessage"), s->themeDraft.id);
      break;
    }
    case ID_OP_TOGGLE_A:
    case ID_OP_TOGGLE_B:
    case ID_OP_TOGGLE_C: {
      auto ss = s->store->startupSettings();
      if (id == ID_OP_TOGGLE_A) ss.setRunAtStartup(!ss.runAtStartup);
      else if (id == ID_OP_TOGGLE_B) ss.setRunAtStartupInTray(!ss.runAtStartupInTray);
      else ss.closeToTray = !ss.closeToTray;
      s->store->setStartupSettings(ss);
      arke_win::syncWindowsAutostart(s->store->startupSettings());
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    }
    case ID_OP_EXPORT:
      doExport(s, hwnd);
      break;
    case ID_OP_IMPORT:
      doImport(s, hwnd);
      break;
    case ID_OP_RESET:
      requestConfirm(s, CF_RESET, trW(lang, "app.resetArchive"), trW(lang, "app.confirmResetArchive"));
      break;
    case ID_CF_CANCEL:
      s->confirmOpen = false;
      s->confirmKind = CF_NONE;
      InvalidateRect(hwnd, nullptr, FALSE);
      break;
    case ID_CF_OK:
      executeConfirm(s);
      break;
    default:
      break;
  }
}

// ---------------------------------------------------------------- input helpers

std::vector<int> focusables(AppState* s) {
  switch (s->modal) {
    case M_ADDEDIT: {
      std::vector<int> v = {F_STORY, F_LOCATION};
      if (s->editNewMoodOpen) { v.push_back(F_CM_EMOJI); v.push_back(F_CM_NAME); }
      return v;
    }
    case M_DETAIL: return {F_REPLY, F_REPLY_LINK};
    case M_THEME: {
      std::vector<int> v = {F_THEME_SEARCH, F_THEME_NAME};
      for (int i = 0; i < 6; ++i) v.push_back(F_TOKEN_BASE + i);
      return v;
    }
    case M_GIFT: return {F_GIFT_TO, F_GIFT_MSG};
    case M_SYNC: return {F_SYNC_ADDR, F_SYNC_CODE};
    default: return {};
  }
}

void cycleFocus(AppState* s, bool back) {
  auto v = focusables(s);
  if (v.empty()) return;
  int cur = -1;
  for (size_t i = 0; i < v.size(); ++i) if (v[i] == s->focusField) cur = static_cast<int>(i);
  int nxt;
  if (cur < 0) nxt = back ? static_cast<int>(v.size()) - 1 : 0;
  else nxt = (cur + (back ? static_cast<int>(v.size()) - 1 : 1)) % static_cast<int>(v.size());
  s->focusField = v[nxt];
}

size_t fieldLimit(int id) {
  if (id >= F_TOKEN_BASE && id < F_TOKEN_BASE + 6) return 7;
  switch (id) {
    case F_CM_EMOJI: return 12;
    case F_CM_NAME: return 40;
    case F_THEME_NAME: return 60;
    case F_LOCATION: return 120;
    case F_REPLY: return 1000;
    case F_REPLY_LINK: return 400;
    case F_GIFT_TO: return 80;
    case F_GIFT_MSG: return 2000;
    case F_THEME_SEARCH: return 60;
    case F_SYNC_ADDR: return 80;
    case F_SYNC_CODE: return 12;
    default: return 400;
  }
}

void eraseLastW(std::wstring& s) {
  if (s.empty()) return;
  if (s.size() >= 2) {
    wchar_t lo = s.back(), hi = s[s.size() - 2];
    if (lo >= 0xDC00 && lo <= 0xDFFF && hi >= 0xD800 && hi <= 0xDBFF) {
      s.pop_back();
      s.pop_back();
      return;
    }
  }
  s.pop_back();
}

void onEnter(AppState* s) {
  if (s->focusField == F_STORY || s->focusField == F_GIFT_MSG) {
    auto& t = s->fields[s->focusField];
    if (t.size() < fieldLimit(s->focusField)) t.push_back(L'\n');
    if (s->focusField == F_GIFT_MSG) onFieldEdited(s);
  } else if (s->focusField == F_REPLY) {
    sendReply(s);
  } else if (s->focusField == F_GIFT_TO) {
    s->focusField = F_GIFT_MSG;
  } else if (s->focusField == F_LOCATION) {
    saveAddEdit(s);
  } else if (s->focusField == F_SYNC_CODE) {
    startDesktopSyncNow(s);
  }
  if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
}

// ---------------------------------------------------------------- window proc

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  auto* s = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case arke_win::WM_ARKE_SYNC_EXCHANGE: {
      if (!s) return 0;
      auto* ex = reinterpret_cast<arke_win::SyncExchange*>(lp);
      if (!ex) return 0;
      try {
        if (ex->op == 2) {
          ex->stamp = s->store->archiveStamp();
        } else if (ex->op == 1 || ex->import) {
          size_t n = s->store->importArchiveBytes(ex->body);
          s->rebuildThumbCache();
          s->refreshTheme();
          ex->count = static_cast<int>(n);
        } else {
          ex->archive = s->store->exportArchiveBytes(s->syncSmallPhotos);
        }
        ex->ok = true;
      } catch (const std::exception& e) {
        ex->error = e.what();
        ex->ok = false;
      }
      return 0;
    }
    case arke_win::WM_ARKE_SYNC_FOUND: {
      if (!s) return 0;
      auto* hosts = reinterpret_cast<std::vector<arke_win::DiscoveredHost>*>(lp);
      if (hosts) {
        if (!hosts->empty() && s->modal == M_SYNC) {
          auto h = hosts->front();
          if (s->fields[F_SYNC_ADDR].empty()) {
            s->fields[F_SYNC_ADDR] = arke_win::toWide(h.host + ":" + std::to_string(h.port));
          }
          if (!s->syncBusy) {
            for (const auto& r : s->syncHistory) {
              if (!r.name.empty() && r.name == h.name && !r.code.empty()) {
                s->fields[F_SYNC_ADDR] = arke_win::toWide(h.host + ":" + std::to_string(h.port));
                s->fields[F_SYNC_CODE] = arke_win::toWide(r.code);
                startDesktopSyncNow(s);
                break;
              }
            }
          }
        }
        delete hosts;
      }
      if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
      return 0;
    }
    case arke_win::WM_ARKE_SYNC_STATUS: {
      if (!s) return 0;
      auto* res = reinterpret_cast<arke_win::SyncOutcome*>(lp);
      if (res) {
        s->syncBusy = false;
        if (res->err.empty()) {
          s->syncStatus = res->skipped ? "uptodate" : "done";
          s->syncStatusError = false;
          std::string addr = syncTrim(arke_win::toUtf8(s->fields[F_SYNC_ADDR]));
          std::string code = syncTrim(arke_win::toUtf8(s->fields[F_SYNC_CODE]));
          std::string canonical = syncCanonical(addr);
          loadSyncHistory(s);
          SyncRecord rec;
          rec.address = canonical;
          rec.code = code;
          rec.stamp = res->stamp;
          rec.count = res->count;
          rec.lastSyncAt = arke_win::isoNow();
          bool found = false;
          for (auto& r : s->syncHistory) {
            if (r.address == canonical) {
              if (rec.stamp.empty()) rec.stamp = r.stamp;
              if (rec.count <= 0) rec.count = r.count;
              rec.name = r.name;
              r = rec;
              found = true;
              break;
            }
          }
          if (!found && !res->skipped) s->syncHistory.insert(s->syncHistory.begin(), rec);
          saveSyncHistory(s);
        } else {
          s->syncStatus = res->err;
          s->syncStatusError = true;
        }
        delete res;
      }
      if (s->hwnd) InvalidateRect(s->hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_CREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
      s = reinterpret_cast<AppState*>(cs->lpCreateParams);
      s->hwnd = hwnd;
      SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(s));

      s->fBrand = mkFont(19, FW_BOLD, L"Consolas");
      s->fDisplay = mkFont(34, 600, L"Segoe UI Semibold");
      s->fH1 = mkFont(24, 600, L"Segoe UI Semibold");
      s->fH2 = mkFont(17, 600, L"Segoe UI Semibold");
      s->fBody = mkFont(14, 400, L"Segoe UI");
      s->fMedium = mkFont(14, 600, L"Segoe UI Semibold");
      s->fSmall = mkFont(12, 400, L"Segoe UI");
      s->fTiny = mkFont(11, 400, L"Segoe UI");
      s->fIcons = mkFont(15, 400, L"Segoe MDL2 Assets");
      s->logo = arke_win::loadPngResource(s->hInst, IDR_LOGO_MARK);

      s->nid.cbSize = sizeof(NOTIFYICONDATAW);
      s->nid.hWnd = hwnd;
      s->nid.uID = 1;
      s->nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
      s->nid.uCallbackMessage = WM_TRAY_ICON;
      s->nid.hIcon = LoadIconW(s->hInst, MAKEINTRESOURCEW(IDI_ARKE_ICON));
      wcsncpy(s->nid.szTip, arke_win::toWide(arke::tr(s->store->language(), "app.tray.tooltip")).c_str(), 127);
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
      s->phase += dt;
      if (!s->dragging && (s->page == 1 || s->page == 0)) {
        s->yawVel *= 0.94f;
        s->yaw += (0.045f + s->yawVel) * static_cast<float>(dt);
      }
      auto approach = [dt](float& cur, float target, float speed) {
        float d = target - cur;
        float step = speed * static_cast<float>(dt);
        if (std::fabs(d) <= step) cur = target;
        else cur += (d > 0 ? step : -step);
      };
      approach(s->drawerAnim, s->menuOpen ? 1.0f : 0.0f, 7.0f);
      approach(s->searchAnim, s->searchOpen ? 1.0f : 0.0f, 9.0f);
      approach(s->modalAnim, s->modal != M_NONE ? 1.0f : 0.0f, 6.5f);
      approach(s->confirmAnim, s->confirmOpen ? 1.0f : 0.0f, 9.0f);
      if (s->giftDirty && s->modal == M_GIFT) {
        s->giftDirty = false;
        regenGiftPreview(s);
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      bool toast = (!s->toastMsg.empty() && GetTickCount64() < s->toastUntil);
      if (!s->toastMsg.empty() && !toast) s->toastMsg.clear();
      // The landing waves move slowly. Repaint them at ~30 fps, not 60.
      s->landingPaintAcc += dt;
      bool landingFrame = false;
      if (s->landingPaintAcc >= 0.032) {
        s->landingPaintAcc = 0.0;
        landingFrame = true;
      }
      bool active = s->page == 1 || (s->page == 0 && landingFrame) || s->modal != M_NONE || s->menuOpen || s->searchOpen || toast ||
                    s->drawerAnim > 0.001f || s->modalAnim > 0.001f || s->confirmAnim > 0.001f || s->searchAnim > 0.001f;
      if (IsWindowVisible(hwnd) && active) InvalidateRect(hwnd, nullptr, FALSE);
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
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);

        if (s->page == 0) {
          paintLandingScene(g, memDc, s, w, h);
        } else {
          if (s->page == 1) {
            paintConstellation(g, memDc, s, w, h);
          } else {
            paintCardsView(g, memDc, s, w, h);
          }
          paintTopBar(g, memDc, s, w);
          if (s->page == 1) paintConstellationHint(g, memDc, s, w, h);
          if (s->searchOpen) paintSearchPanel(g, memDc, s, w, h);
        }

        if (s->menuOpen || s->drawerAnim > 0.001f) paintDrawer(g, memDc, s, w, h);

        if (s->modal != M_NONE) {
          modalBackdrop(s, g, w, h);
          switch (s->modal) {
            case M_ADDEDIT: paintAddEditModal(s, g, memDc, w, h); break;
            case M_DETAIL: paintDetailModal(s, g, memDc, w, h); break;
            case M_GIFT: paintGiftModal(s, g, memDc, w, h); break;
            case M_THEME: paintThemeModal(s, g, memDc, w, h); break;
            case M_OPTIONS: paintOptionsModal(s, g, memDc, w, h); break;
            case M_ABOUT: paintAboutModal(s, g, memDc, w, h); break;
            case M_SYNC: paintSyncModal(s, g, memDc, w, h); break;
            default: break;
          }
          if (s->confirmOpen) paintConfirmModal(s, g, memDc, w, h);
        }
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
      if (newHover < 0 && s->modal == M_NONE && !s->menuOpen && !s->confirmOpen) {
        float best = 1e9f;
        for (const auto& ih : s->itemHits) {
          if (ih.circular) {
            if (s->page == 2) continue;
            float ddx = static_cast<float>(pt.x) - ih.x, ddy = static_cast<float>(pt.y) - ih.y;
            float d2 = ddx * ddx + ddy * ddy;
            if (d2 <= ih.r * ih.r && d2 < best) { best = d2; newBall = ih.id; }
          } else if (PtInRect(&ih.rc, pt) && s->page == 2) {
            newBall = ih.id;
            break;
          }
        }
      }
      bool changed = (newHover != s->hoverId) || (newBall != s->hoverBall);
      s->hoverId = newHover;
      s->hoverBall = newBall;
      if (changed) InvalidateRect(hwnd, nullptr, FALSE);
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
      for (auto it = s->zones.rbegin(); it != s->zones.rend(); ++it) {
        if (!PtInRect(&it->rc, pt)) continue;
        if (isFieldZone(it->id)) {
          s->focusField = it->id;
          InvalidateRect(hwnd, nullptr, FALSE);
        } else {
          handleZone(s, it->id, hwnd);
        }
        return 0;
      }
      if (s->confirmOpen || s->modal != M_NONE || s->menuOpen) return 0;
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
        for (const auto& ih : s->itemHits) {
          if (s->page == 0) {
            float ddx = static_cast<float>(pt.x) - ih.x, ddy = static_cast<float>(pt.y) - ih.y;
            if (ddx * ddx + ddy * ddy <= ih.r * ih.r) { openDetail(s, ih.id); break; }
          } else if (PtInRect(&ih.rc, pt)) {
            openDetail(s, ih.id);
            break;
          }
        }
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
            float ddx = static_cast<float>(pt.x) - ih.x, ddy = static_cast<float>(pt.y) - ih.y;
            float d2 = ddx * ddx + ddy * ddy;
            if (d2 <= ih.r * ih.r && d2 < best) { best = d2; pick = ih.id; }
          }
          if (!pick.empty()) openDetail(s, pick);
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
      if (s->confirmOpen) return 0;
      if (s->modal == M_THEME) {
        if (PtInRect(&s->themeListRect, pt)) {
          s->themeScroll = std::clamp(s->themeScroll - delta / 2, 0, s->themeMaxScroll);
          InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
      }
      if (s->modal == M_DETAIL) {
        if (PtInRect(&s->replyListRect, pt)) {
          s->replyScroll = std::clamp(s->replyScroll - delta / 2, 0, s->replyMaxScroll);
          InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
      }
      if (s->modal != M_NONE) return 0;
      if (s->menuOpen) return 0;
      if (s->page == 1) {
        if (s->searchOpen && PtInRect(&s->searchInputRc, pt)) return 0;
        s->camDist = std::clamp(s->camDist - (delta / 120.0f) * 1.1f, 4.5f, 28.0f);
        InvalidateRect(hwnd, nullptr, FALSE);
      } else if (s->page == 2) {
        s->scrollY = std::clamp(s->scrollY - delta / 2, 0, s->maxScrollY);
        InvalidateRect(hwnd, nullptr, FALSE);
      }
      return 0;
    }
    case WM_RBUTTONUP:
      if (s) {
        if (s->confirmOpen) { s->confirmOpen = false; s->confirmKind = CF_NONE; InvalidateRect(hwnd, nullptr, FALSE); }
        else if (s->modal != M_NONE) closeModal(s);
        else if (s->menuOpen) { s->menuOpen = false; s->langOpen = false; InvalidateRect(hwnd, nullptr, FALSE); }
        else if (s->searchOpen) {
          s->searchOpen = false;
          if (s->focusField == F_SEARCH) s->focusField = 0;
          s->searchText.clear();
          s->filterMood = "all";
          InvalidateRect(hwnd, nullptr, FALSE);
        }
      }
      return 0;
    case WM_CHAR: {
      if (!s) return 0;
      wchar_t ch = static_cast<wchar_t>(wp);
      if (ch < 32 || ch == 127) return 0;
      if (s->focusField == 0 || s->confirmOpen) return 0;
      if (s->focusField == F_SEARCH) {
        if (s->searchText.size() < 80) s->searchText.push_back(ch);
        s->hoverBall.clear();
      } else {
        auto& t = s->fields[s->focusField];
        if (t.size() < fieldLimit(s->focusField)) t.push_back(ch);
        onFieldEdited(s);
      }
      InvalidateRect(hwnd, nullptr, FALSE);
      return 0;
    }
    case WM_KEYDOWN: {
      if (!s) return 0;
      if (wp == VK_ESCAPE) {
        if (s->confirmOpen) { s->confirmOpen = false; s->confirmKind = CF_NONE; InvalidateRect(hwnd, nullptr, FALSE); }
        else if (s->modal != M_NONE) closeModal(s);
        else if (s->menuOpen) { s->menuOpen = false; s->langOpen = false; InvalidateRect(hwnd, nullptr, FALSE); }
        else if (s->searchOpen) {
          s->searchOpen = false;
          if (s->focusField == F_SEARCH) s->focusField = 0;
          s->searchText.clear();
          s->filterMood = "all";
          s->hoverBall.clear();
          InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
      }
      if (s->focusField != 0 && !s->confirmOpen) {
        if (wp == VK_BACK) {
          if (s->focusField == F_SEARCH) {
            eraseLastW(s->searchText);
            s->hoverBall.clear();
          } else {
            auto& t = s->fields[s->focusField];
            if (!t.empty()) {
              eraseLastW(t);
              onFieldEdited(s);
            }
          }
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wp == VK_TAB) {
          cycleFocus(s, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
          InvalidateRect(hwnd, nullptr, FALSE);
          return 0;
        }
        if (wp == VK_RETURN) {
          onEnter(s);
          return 0;
        }
      }
      if (wp == 'F' && s->modal == M_NONE && !s->menuOpen && !s->confirmOpen && s->page >= 1 && s->focusField == 0) {
        s->searchOpen = !s->searchOpen;
        if (s->searchOpen) {
          s->focusField = F_SEARCH;
        } else {
          s->searchText.clear();
          s->filterMood = "all";
          s->hoverBall.clear();
        }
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
          const std::string trayLang = s->store->language();
          AppendMenuW(menu, MF_STRING, ID_TRAY_SHOW, arke_win::toWide(arke::tr(trayLang, "app.tray.open")).c_str());
          AppendMenuW(menu, MF_STRING, ID_TRAY_ADD, (L"+ " + arke_win::toWide(arke::tr(trayLang, "common.addMemory"))).c_str());
          AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
          AppendMenuW(menu, MF_STRING, ID_TRAY_QUIT, arke_win::toWide(arke::tr(trayLang, "app.tray.quit")).c_str());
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
      if (s) s->syncServer.stop();
      if (s && s->trayAdded) Shell_NotifyIconW(NIM_DELETE, &s->nid);
      if (s) {
        DeleteObject(s->fBrand);
        DeleteObject(s->fDisplay);
        DeleteObject(s->fH1);
        DeleteObject(s->fH2);
        DeleteObject(s->fBody);
        DeleteObject(s->fMedium);
        DeleteObject(s->fSmall);
        DeleteObject(s->fTiny);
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
  arke_win::initWinsock();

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
  if (cmd.find(L"--cards") != std::wstring::npos) state.page = 2;

  HWND hwnd = CreateWindowExW(0, L"ArkEWin32Main", L"ARK-E",
                              WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1240, 820,
                              nullptr, nullptr, hInst, &state);

  bool startInTray = false;
  if (cmd.find(L"--tray") != std::wstring::npos || cmd.find(L"--minimized") != std::wstring::npos) startInTray = true;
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

  arke_win::cleanupWinsock();
  Gdiplus::GdiplusShutdown(gdiToken);
  if (hMutex) CloseHandle(hMutex);
  return static_cast<int>(msg.wParam);
}

#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "win_common.hpp"

#ifndef IDR_LOGO_MARK
#define IDR_LOGO_MARK 102
#endif

namespace arke_win {

inline void paintCardBox(HDC hdc, RECT rc, COLORREF bgColor, COLORREF borderColor) {
  Gdiplus::Graphics g(hdc);
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  Gdiplus::Color b(255, GetRValue(bgColor), GetGValue(bgColor), GetBValue(bgColor));
  Gdiplus::Color l(255, GetRValue(borderColor), GetGValue(borderColor), GetBValue(borderColor));
  Gdiplus::SolidBrush brush(b);
  Gdiplus::Pen pen(l, 1.0f);
  g.FillRectangle(&brush, static_cast<INT>(rc.left), static_cast<INT>(rc.top),
                  static_cast<INT>(rc.right - rc.left), static_cast<INT>(rc.bottom - rc.top));
  g.DrawRectangle(&pen, static_cast<INT>(rc.left), static_cast<INT>(rc.top),
                  static_cast<INT>(rc.right - rc.left - 1), static_cast<INT>(rc.bottom - rc.top - 1));
}

// =========================================================================
// 1. ABOUT DIALOG
// =========================================================================
inline void showAboutModal(HWND parent, HINSTANCE hInst, const std::string& lang, const arke::ThemeConfig& t) {
  struct State {
    HINSTANCE hInst;
    std::string lang;
    ThemeBrushes br;
    HFONT fTitle = nullptr, fBody = nullptr;
    std::unique_ptr<Gdiplus::Bitmap> logo;
  };
  auto* st = new State{hInst, lang};
  st->br.rebuild(t);
  st->fTitle = createUiFont(15, true);
  st->fBody = createUiFont(10, false);
  st->logo = loadPngResource(hInst, IDR_LOGO_MARK);

  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
      auto* s = reinterpret_cast<State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
      switch (msg) {
        case WM_CREATE: {
          auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
          s = reinterpret_cast<State*>(cs->lpCreateParams);
          SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(s));

          HWND hAttr = CreateWindowExW(0, L"STATIC",
              L"designed by Mohsen Jafari(mh3n.com) from Dahgan(Dahgan.com). with the help of Parsegan(parsegan.com) brand identity designs.",
              WS_CHILD | WS_VISIBLE | SS_CENTER, 28, 175, 404, 56, hwnd, nullptr, s->hInst, nullptr);
          SendMessageW(hAttr, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);

          auto mkLink = [&](int id, const wchar_t* text, int x) {
            HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                     x, 245, 96, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), s->hInst, nullptr);
            SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          };
          mkLink(101, L"mh3n.com", 28);
          mkLink(102, L"Dahgan.com", 130);
          mkLink(103, L"parsegan.com", 232);
          mkLink(104, L"mh3nj", 334);

          HWND hClose = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(s->lang, "app.themeStudio.close")).c_str(),
                                        WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 330, 294, 102, 32,
                                        hwnd, reinterpret_cast<HMENU>(IDOK), s->hInst, nullptr);
          SendMessageW(hClose, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          return 0;
        }
        case WM_CTLCOLORSTATIC:
          if (s) {
            SetTextColor(reinterpret_cast<HDC>(wp), s->br.cFg);
            SetBkColor(reinterpret_cast<HDC>(wp), s->br.cBg);
            return reinterpret_cast<LRESULT>(s->br.bg);
          }
          break;
        case WM_PAINT:
          if (s) {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT cr; GetClientRect(hwnd, &cr);
            FillRect(hdc, &cr, s->br.bg);
            if (s->logo) {
              Gdiplus::Graphics g(hdc);
              g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
              g.DrawImage(s->logo.get(), 194, 20, 72, 72);
            }
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, s->br.cFg);
            HFONT old = static_cast<HFONT>(SelectObject(hdc, s->fTitle));
            RECT tr{20, 104, 440, 136};
            DrawTextW(hdc, L"ARK-E", -1, &tr, DT_CENTER | DT_SINGLELINE);
            SelectObject(hdc, s->fBody);
            SetTextColor(hdc, s->br.cMuted);
            RECT sub{20, 138, 440, 162};
            std::wstring tag = toWide(arke::tr(s->lang, "app.tagline"));
            DrawTextW(hdc, tag.c_str(), -1, &sub, DT_CENTER | DT_SINGLELINE);
            SelectObject(hdc, old);
            EndPaint(hwnd, &ps);
            return 0;
          }
          break;
        case WM_COMMAND:
          switch (LOWORD(wp)) {
            case 101: ShellExecuteW(nullptr, L"open", L"https://mh3n.com", nullptr, nullptr, SW_SHOWNORMAL); break;
            case 102: ShellExecuteW(nullptr, L"open", L"https://dahgan.com", nullptr, nullptr, SW_SHOWNORMAL); break;
            case 103: ShellExecuteW(nullptr, L"open", L"https://parsegan.com", nullptr, nullptr, SW_SHOWNORMAL); break;
            case 104: ShellExecuteW(nullptr, L"open", L"https://github.com/mh3nj", nullptr, nullptr, SW_SHOWNORMAL); break;
            case IDOK: case IDCANCEL: DestroyWindow(hwnd); break;
          }
          return 0;
        case WM_CLOSE: DestroyWindow(hwnd); return 0;
        case WM_NCDESTROY:
          if (s) {
            DeleteObject(s->fTitle);
            DeleteObject(s->fBody);
            delete s;
          }
          return 0;
      }
      return DefWindowProcW(hwnd, msg, wp, lp);
    };
    wc.hInstance = hInst;
    wc.lpszClassName = L"ArkEAboutModal";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    registered = true;
  }

  DWORD exStyle = WS_EX_DLGMODALFRAME | (arke::isRtlLanguage(lang) ? WS_EX_LAYOUTRTL : 0);
  HWND hwnd = CreateWindowExW(exStyle, L"ArkEAboutModal", toWide(arke::tr(lang, "app.about.title")).c_str(),
                              WS_POPUP | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 476, 380,
                              parent, nullptr, hInst, st);
  runModalLoop(hwnd, parent);
}

// =========================================================================
// 2. SETTINGS DIALOG (9 Languages + 3 Startup/Tray Options + ZIP Export/Import)
// =========================================================================
inline void showSettingsModal(HWND parent, HINSTANCE hInst, arke::VaultStore& store, std::function<void()> onRefresh) {
  struct State {
    HINSTANCE hInst;
    arke::VaultStore& store;
    std::function<void()> onRefresh;
    ThemeBrushes br;
    HFONT fBody = nullptr, fBold = nullptr;
    HWND cbLang = nullptr, ckA = nullptr, ckB = nullptr, ckC = nullptr;
  };
  auto* st = new State{hInst, store, std::move(onRefresh)};
  st->br.rebuild(store.activeTheme());
  st->fBody = createUiFont(10, false);
  st->fBold = createUiFont(10, true);

  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
      auto* s = reinterpret_cast<State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
      switch (msg) {
        case WM_CREATE: {
          auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
          s = reinterpret_cast<State*>(cs->lpCreateParams);
          SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(s));

          const std::string& lang = s->store.language();
          HWND lHdr = CreateWindowExW(0, L"STATIC", toWide(arke::tr(lang, "app.language")).c_str(),
                                      WS_CHILD | WS_VISIBLE, 24, 18, 410, 22, hwnd, nullptr, s->hInst, nullptr);
          SendMessageW(lHdr, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBold), TRUE);

          s->cbLang = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                      WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                      24, 44, 410, 220, hwnd, reinterpret_cast<HMENU>(201), s->hInst, nullptr);
          SendMessageW(s->cbLang, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          const auto& langs = arke::supportedLanguages();
          int cur = 0;
          for (size_t i = 0; i < langs.size(); ++i) {
            std::wstring label = toWide(langs[i].nativeName + " (" + langs[i].shortCode + ")");
            SendMessageW(s->cbLang, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
            if (langs[i].code == lang) cur = static_cast<int>(i);
          }
          SendMessageW(s->cbLang, CB_SETCURSEL, cur, 0);

          HWND tHdr = CreateWindowExW(0, L"STATIC", L"Startup & System Tray",
                                      WS_CHILD | WS_VISIBLE, 24, 92, 410, 22, hwnd, nullptr, s->hInst, nullptr);
          SendMessageW(tHdr, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBold), TRUE);

          auto ss = s->store.startupSettings();
          s->ckA = CreateWindowExW(0, L"BUTTON", L"a. Run at startup",
                                   WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 24, 120, 410, 24,
                                   hwnd, reinterpret_cast<HMENU>(202), s->hInst, nullptr);
          s->ckB = CreateWindowExW(0, L"BUTTON", L"b. Run at startup in tray",
                                   WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 24, 148, 410, 24,
                                   hwnd, reinterpret_cast<HMENU>(203), s->hInst, nullptr);
          s->ckC = CreateWindowExW(0, L"BUTTON", L"c. Close to tray",
                                   WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX, 24, 176, 410, 24,
                                   hwnd, reinterpret_cast<HMENU>(204), s->hInst, nullptr);
          SendMessageW(s->ckA, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          SendMessageW(s->ckB, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          SendMessageW(s->ckC, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          SendMessageW(s->ckA, BM_SETCHECK, ss.runAtStartup ? BST_CHECKED : BST_UNCHECKED, 0);
          SendMessageW(s->ckB, BM_SETCHECK, ss.runAtStartupInTray ? BST_CHECKED : BST_UNCHECKED, 0);
          SendMessageW(s->ckC, BM_SETCHECK, ss.closeToTray ? BST_CHECKED : BST_UNCHECKED, 0);

          HWND vHdr = CreateWindowExW(0, L"STATIC", L"Offline Vault",
                                      WS_CHILD | WS_VISIBLE, 24, 218, 410, 22, hwnd, nullptr, s->hInst, nullptr);
          SendMessageW(vHdr, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBold), TRUE);

          HWND bExp = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "app.exportArchive")).c_str(),
                                      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 24, 246, 200, 32,
                                      hwnd, reinterpret_cast<HMENU>(205), s->hInst, nullptr);
          HWND bImp = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "app.importArchive")).c_str(),
                                      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 234, 246, 200, 32,
                                      hwnd, reinterpret_cast<HMENU>(206), s->hInst, nullptr);
          HWND bRes = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "app.resetArchive")).c_str(),
                                      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 24, 286, 410, 32,
                                      hwnd, reinterpret_cast<HMENU>(207), s->hInst, nullptr);
          HWND bClose = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "app.themeStudio.close")).c_str(),
                                        WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 324, 336, 110, 32,
                                        hwnd, reinterpret_cast<HMENU>(IDOK), s->hInst, nullptr);
          for (HWND h : {bExp, bImp, bRes, bClose}) SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          return 0;
        }
        case WM_CTLCOLORSTATIC:
          if (s) {
            SetTextColor(reinterpret_cast<HDC>(wp), s->br.cFg);
            SetBkColor(reinterpret_cast<HDC>(wp), s->br.cBg);
            return reinterpret_cast<LRESULT>(s->br.bg);
          }
          break;
        case WM_PAINT:
          if (s) {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT cr; GetClientRect(hwnd, &cr);
            FillRect(hdc, &cr, s->br.bg);
            EndPaint(hwnd, &ps);
            return 0;
          }
          break;
        case WM_COMMAND: {
          if (!s) break;
          int id = LOWORD(wp);
          int code = HIWORD(wp);
          if (id == 201 && code == CBN_SELCHANGE) {
            int sel = static_cast<int>(SendMessageW(s->cbLang, CB_GETCURSEL, 0, 0));
            const auto& langs = arke::supportedLanguages();
            if (sel >= 0 && sel < static_cast<int>(langs.size())) {
              s->store.setLanguage(langs[sel].code);
              if (s->onRefresh) s->onRefresh();
            }
          } else if (id == 202 || id == 203 || id == 204) {
            bool a = SendMessageW(s->ckA, BM_GETCHECK, 0, 0) == BST_CHECKED;
            bool b = SendMessageW(s->ckB, BM_GETCHECK, 0, 0) == BST_CHECKED;
            bool c = SendMessageW(s->ckC, BM_GETCHECK, 0, 0) == BST_CHECKED;
            if (id == 202 && a && b) {
              b = false;
              SendMessageW(s->ckB, BM_SETCHECK, BST_UNCHECKED, 0);
            } else if (id == 203 && b && a) {
              a = false;
              SendMessageW(s->ckA, BM_SETCHECK, BST_UNCHECKED, 0);
            }
            arke::StartupSettings ns;
            ns.runAtStartup = a;
            ns.runAtStartupInTray = b;
            ns.closeToTray = c;
            ns.enforceMutualExclusion();
            s->store.setStartupSettings(ns);
            syncWindowsAutostart(ns);
          } else if (id == 205) {
            auto dst = saveFileDialog(hwnd, L"arke-archive.arke", L"ARK-E Archive (*.arke;*.zip)\0*.arke;*.zip\0", L"arke");
            if (!dst.empty()) {
              try {
                s->store.exportArchiveZip(arke::fs::path(dst));
                MessageBoxW(hwnd, toWide(arke::tr(s->store.language(), "app.toasts.archiveExported")).c_str(), L"ARK-E", MB_OK);
              } catch (const std::exception& e) {
                MessageBoxW(hwnd, toWide(e.what()).c_str(), L"ARK-E", MB_ICONERROR);
              }
            }
          } else if (id == 206) {
            auto src = openZipDialog(hwnd);
            if (!src.empty()) {
              try {
                s->store.importArchiveZip(arke::fs::path(src));
                if (s->onRefresh) s->onRefresh();
                MessageBoxW(hwnd, toWide(arke::tr(s->store.language(), "app.toasts.archiveImported")).c_str(), L"ARK-E", MB_OK);
              } catch (const std::exception& e) {
                MessageBoxW(hwnd, toWide(e.what()).c_str(), L"ARK-E", MB_ICONERROR);
              }
            }
          } else if (id == 207) {
            if (MessageBoxW(hwnd, toWide(arke::tr(s->store.language(), "app.confirmResetArchive")).c_str(),
                            L"ARK-E", MB_YESNO | MB_ICONWARNING) == IDYES) {
              s->store.resetArchive();
              if (s->onRefresh) s->onRefresh();
            }
          } else if (id == IDOK || id == IDCANCEL) {
            DestroyWindow(hwnd);
          }
          return 0;
        }
        case WM_CLOSE: DestroyWindow(hwnd); return 0;
        case WM_NCDESTROY:
          if (s) {
            DeleteObject(s->fBody);
            DeleteObject(s->fBold);
            delete s;
          }
          return 0;
      }
      return DefWindowProcW(hwnd, msg, wp, lp);
    };
    wc.hInstance = hInst;
    wc.lpszClassName = L"ArkESettingsModal";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    registered = true;
  }

  const std::string lang = store.language();
  DWORD exStyle = WS_EX_DLGMODALFRAME | (arke::isRtlLanguage(lang) ? WS_EX_LAYOUTRTL : 0);
  HWND hwnd = CreateWindowExW(exStyle, L"ArkESettingsModal", toWide(arke::tr(lang, "atlas.options")).c_str(),
                              WS_POPUP | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 474, 424,
                              parent, nullptr, hInst, st);
  runModalLoop(hwnd, parent);
}

// =========================================================================
// 3. THEME STUDIO DIALOG (34 mh3nj-themes + Add/Edit/Delete/Apply/Save/Apply&Save)
// =========================================================================
inline void showThemeStudioModal(HWND parent, HINSTANCE hInst, arke::VaultStore& store, std::function<void()> onThemeChanged) {
  struct State {
    HINSTANCE hInst;
    arke::VaultStore& store;
    std::function<void()> onThemeChanged;
    arke::ThemeConfig draft;
    std::string filter = "all";
    ThemeBrushes br;
    HFONT fBody = nullptr, fBold = nullptr;
    HWND edSearch = nullptr, listThemes = nullptr;
    HWND edName = nullptr, cbVariant = nullptr;
    HWND edTokens[6]{};
    HWND btnPick[6]{};
    HWND btnDelReset = nullptr;
    std::vector<arke::ThemeConfig> visibleThemes;
    bool updatingFields = false;

    std::string& tokenRef(int idx) {
      switch (idx) {
        case 0: return draft.bg;
        case 1: return draft.bg2;
        case 2: return draft.fg;
        case 3: return draft.fgMuted;
        case 4: return draft.accent;
        default: return draft.line;
      }
    }

    void rebuildThemeList() {
      SendMessageW(listThemes, LB_RESETCONTENT, 0, 0);
      visibleThemes.clear();
      wchar_t buf[128]{};
      GetWindowTextW(edSearch, buf, 128);
      std::string q = toUtf8(buf);
      std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

      std::string savedId = store.savedTheme().id;
      for (const auto& t : store.allThemes()) {
        if (filter == "dark" && t.variant != "dark") continue;
        if (filter == "light" && t.variant != "light") continue;
        if (filter == "custom" && !t.isCustom && !t.isEdited) continue;
        if (!q.empty()) {
          std::string n = t.name + " " + t.family;
          std::transform(n.begin(), n.end(), n.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
          if (n.find(q) == std::string::npos) continue;
        }
        std::string label = t.name + "  [" + t.variant + "]";
        if (t.id == savedId) label += " *";
        if (t.isEdited) label += " (edited)";
        if (t.isCustom) label += " (custom)";
        visibleThemes.push_back(t);
        SendMessageW(listThemes, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(toWide(label).c_str()));
      }
    }

    void syncFieldsFromDraft(HWND hwnd) {
      updatingFields = true;
      SetWindowTextW(edName, toWide(draft.name).c_str());
      SendMessageW(cbVariant, CB_SETCURSEL, draft.variant == "light" ? 1 : 0, 0);
      for (int i = 0; i < 6; ++i) {
        SetWindowTextW(edTokens[i], toWide(tokenRef(i)).c_str());
      }
      if (draft.isCustom) {
        SetWindowTextW(btnDelReset, toWide(arke::tr(store.language(), "common.delete")).c_str());
        EnableWindow(btnDelReset, TRUE);
      } else {
        SetWindowTextW(btnDelReset, toWide(arke::tr(store.language(), "app.themeStudio.resetDefault")).c_str());
        EnableWindow(btnDelReset, draft.isEdited ? TRUE : FALSE);
      }
      updatingFields = false;
      InvalidateRect(hwnd, nullptr, TRUE);
    }
  };

  auto* st = new State{hInst, store, std::move(onThemeChanged), store.activeTheme()};
  st->br.rebuild(store.activeTheme());
  st->fBody = createUiFont(9, false);
  st->fBold = createUiFont(10, true);

  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
      auto* s = reinterpret_cast<State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
      switch (msg) {
        case WM_CREATE: {
          auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
          s = reinterpret_cast<State*>(cs->lpCreateParams);
          SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(s));

          const std::string& lang = s->store.language();
          HWND bNew = CreateWindowExW(0, L"BUTTON", toWide("+ " + arke::tr(lang, "app.themeStudio.newTheme")).c_str(),
                                      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 570, 14, 130, 28,
                                      hwnd, reinterpret_cast<HMENU>(301), s->hInst, nullptr);
          HWND bClose = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "app.themeStudio.close")).c_str(),
                                        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 710, 14, 96, 28,
                                        hwnd, reinterpret_cast<HMENU>(IDOK), s->hInst, nullptr);
          SendMessageW(bNew, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          SendMessageW(bClose, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);

          s->edSearch = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 18, 52, 360, 26,
                                        hwnd, reinterpret_cast<HMENU>(302), s->hInst, nullptr);
          SendMessageW(s->edSearch, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);

          auto mkFilt = [&](int id, const char* key, int x) {
            HWND b = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, key)).c_str(),
                                     WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, x, 84, 84, 24,
                                     hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), s->hInst, nullptr);
            SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          };
          mkFilt(303, "app.themeStudio.filters.all", 18);
          mkFilt(304, "app.themeStudio.filters.dark", 108);
          mkFilt(305, "app.themeStudio.filters.light", 198);
          mkFilt(306, "app.themeStudio.filters.custom", 288);

          s->listThemes = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", nullptr,
                                          WS_CHILD | WS_VISIBLE | LBS_NOTIFY | WS_VSCROLL,
                                          18, 114, 360, 412, hwnd, reinterpret_cast<HMENU>(307), s->hInst, nullptr);
          SendMessageW(s->listThemes, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);

          // Right inspector
          s->edName = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                      400, 168, 280, 26, hwnd, reinterpret_cast<HMENU>(308), s->hInst, nullptr);
          s->cbVariant = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                         690, 168, 116, 80, hwnd, reinterpret_cast<HMENU>(309), s->hInst, nullptr);
          SendMessageW(s->edName, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          SendMessageW(s->cbVariant, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          SendMessageW(s->cbVariant, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"dark"));
          SendMessageW(s->cbVariant, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"light"));

          const char* tokKeys[6] = {"app.themeStudio.tokens.bg", "app.themeStudio.tokens.bg2",
                                    "app.themeStudio.tokens.fg", "app.themeStudio.tokens.fgMuted",
                                    "app.themeStudio.tokens.accent", "app.themeStudio.tokens.line"};
          for (int i = 0; i < 6; ++i) {
            int y = 208 + i * 34;
            HWND l = CreateWindowExW(0, L"STATIC", toWide(arke::tr(lang, tokKeys[i])).c_str(),
                                     WS_CHILD | WS_VISIBLE, 400, y + 4, 170, 22, hwnd, nullptr, s->hInst, nullptr);
            SendMessageW(l, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
            s->edTokens[i] = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                             580, y, 120, 26, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(320 + i)), s->hInst, nullptr);
            SendMessageW(s->edTokens[i], WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
            s->btnPick[i] = CreateWindowExW(0, L"BUTTON", L"Pick", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                            710, y, 96, 26, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(330 + i)), s->hInst, nullptr);
            SendMessageW(s->btnPick[i], WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          }

          HWND bApply = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "app.themeStudio.apply")).c_str(),
                                        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 400, 428, 120, 32,
                                        hwnd, reinterpret_cast<HMENU>(340), s->hInst, nullptr);
          HWND bSave = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "common.save")).c_str(),
                                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 530, 428, 120, 32,
                                       hwnd, reinterpret_cast<HMENU>(341), s->hInst, nullptr);
          HWND bAppSave = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "app.themeStudio.applyAndSave")).c_str(),
                                          WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 660, 428, 146, 32,
                                          hwnd, reinterpret_cast<HMENU>(342), s->hInst, nullptr);
          HWND bDup = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "app.themeStudio.duplicate")).c_str(),
                                      WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 400, 472, 195, 32,
                                      hwnd, reinterpret_cast<HMENU>(343), s->hInst, nullptr);
          s->btnDelReset = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "common.delete")).c_str(),
                                           WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 605, 472, 201, 32,
                                           hwnd, reinterpret_cast<HMENU>(344), s->hInst, nullptr);
          for (HWND h : {bApply, bSave, bAppSave, bDup, s->btnDelReset}) {
            SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          }

          s->rebuildThemeList();
          s->syncFieldsFromDraft(hwnd);
          return 0;
        }
        case WM_CTLCOLORSTATIC:
          if (s) {
            SetTextColor(reinterpret_cast<HDC>(wp), s->br.cFg);
            SetBkColor(reinterpret_cast<HDC>(wp), s->br.cBg);
            return reinterpret_cast<LRESULT>(s->br.bg);
          }
          break;
        case WM_PAINT:
          if (s) {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT cr; GetClientRect(hwnd, &cr);
            FillRect(hdc, &cr, s->br.bg);

            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, s->br.cFg);
            HFONT old = static_cast<HFONT>(SelectObject(hdc, s->fBold));
            std::wstring title = toWide(arke::tr(s->store.language(), "app.themeStudio.title"));
            RECT tr{18, 16, 550, 42};
            DrawTextW(hdc, title.c_str(), -1, &tr, DT_LEFT | DT_SINGLELINE);

            // Live Preview Box using draft theme colors!
            Gdiplus::Graphics g(hdc);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::SolidBrush pBg(toGpColor(s->draft.bg));
            Gdiplus::SolidBrush pAcc(toGpColor(s->draft.accent));
            Gdiplus::Pen pLine(toGpColor(s->draft.line), 1.5f);
            g.FillRectangle(&pBg, 400, 52, 406, 100);
            g.DrawRectangle(&pLine, 400, 52, 406, 100);

            SetTextColor(hdc, toColorRef(s->draft.fg));
            RECT pTitle{414, 62, 790, 86};
            DrawTextW(hdc, toWide(s->draft.name + " · " + s->draft.variant).c_str(), -1, &pTitle, DT_LEFT | DT_SINGLELINE);

            SelectObject(hdc, s->fBody);
            SetTextColor(hdc, toColorRef(s->draft.fgMuted));
            RECT pSub{414, 88, 790, 110};
            DrawTextW(hdc, L"Personal memory archive · lightweight offline vault", -1, &pSub, DT_LEFT | DT_SINGLELINE);

            g.FillRectangle(&pAcc, 414, 116, 128, 24);
            SetTextColor(hdc, toColorRef(arke::contrastOnAccent(s->draft.accent)));
            RECT pBtn{414, 116, 542, 140};
            DrawTextW(hdc, L"ACTIVE ACCENT", -1, &pBtn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            // Mini swatches next to Pick buttons
            for (int i = 0; i < 6; ++i) {
              Gdiplus::SolidBrush sb(toGpColor(s->tokenRef(i)));
              g.FillRectangle(&sb, 552, 208 + i * 34 + 2, 20, 22);
              g.DrawRectangle(&pLine, 552, 208 + i * 34 + 2, 20, 22);
            }

            SelectObject(hdc, old);
            EndPaint(hwnd, &ps);
            return 0;
          }
          break;
        case WM_COMMAND: {
          if (!s) break;
          int id = LOWORD(wp);
          int code = HIWORD(wp);
          if (id == 302 && code == EN_CHANGE) {
            s->rebuildThemeList();
          } else if (id >= 303 && id <= 306) {
            static const char* flts[4] = {"all", "dark", "light", "custom"};
            s->filter = flts[id - 303];
            s->rebuildThemeList();
          } else if (id == 307 && code == LBN_SELCHANGE) {
            int sel = static_cast<int>(SendMessageW(s->listThemes, LB_GETCURSEL, 0, 0));
            if (sel >= 0 && sel < static_cast<int>(s->visibleThemes.size())) {
              s->draft = s->visibleThemes[sel];
              s->store.setPreviewTheme(s->draft);
              s->br.rebuild(s->draft);
              if (s->onThemeChanged) s->onThemeChanged();
              s->syncFieldsFromDraft(hwnd);
            }
          } else if (id == 308 && code == EN_CHANGE && !s->updatingFields) {
            wchar_t b[128]{}; GetWindowTextW(s->edName, b, 128);
            s->draft.name = toUtf8(b);
            InvalidateRect(hwnd, nullptr, FALSE);
          } else if (id == 309 && code == CBN_SELCHANGE && !s->updatingFields) {
            int sel = static_cast<int>(SendMessageW(s->cbVariant, CB_GETCURSEL, 0, 0));
            s->draft.variant = (sel == 1) ? "light" : "dark";
            InvalidateRect(hwnd, nullptr, FALSE);
          } else if (id >= 320 && id <= 325 && code == EN_CHANGE && !s->updatingFields) {
            int idx = id - 320;
            wchar_t b[16]{}; GetWindowTextW(s->edTokens[idx], b, 16);
            std::string hx = toUtf8(b);
            if (arke::isValidHex(hx)) {
              s->tokenRef(idx) = arke::normalizeHex(hx, s->tokenRef(idx));
              InvalidateRect(hwnd, nullptr, FALSE);
            }
          } else if (id >= 330 && id <= 335) {
            int idx = id - 330;
            if (pickColorDialog(hwnd, s->tokenRef(idx))) {
              s->syncFieldsFromDraft(hwnd);
            }
          } else if (id == 301) {
            arke::ThemeConfig nt = s->store.activeTheme();
            nt.id = arke::generateUniqueId("custom");
            nt.name = "My Theme";
            nt.family = "Custom";
            nt.isCustom = true;
            nt.isEdited = false;
            s->draft = s->store.saveThemeToCatalog(nt);
            s->rebuildThemeList();
            s->syncFieldsFromDraft(hwnd);
          } else if (id == 340) { // Apply (preview)
            s->store.setPreviewTheme(s->draft);
            s->br.rebuild(s->draft);
            if (s->onThemeChanged) s->onThemeChanged();
            InvalidateRect(hwnd, nullptr, TRUE);
          } else if (id == 341) { // Save
            s->draft = s->store.saveThemeToCatalog(s->draft);
            s->rebuildThemeList();
            s->syncFieldsFromDraft(hwnd);
          } else if (id == 342) { // Apply & Save
            s->store.applyAndSaveTheme(s->draft);
            s->draft = s->store.savedTheme();
            s->br.rebuild(s->draft);
            if (s->onThemeChanged) s->onThemeChanged();
            s->rebuildThemeList();
            s->syncFieldsFromDraft(hwnd);
          } else if (id == 343) { // Duplicate
            arke::ThemeConfig cp = s->draft;
            cp.id = arke::generateUniqueId("custom");
            cp.name = s->draft.name + " Copy";
            cp.family = "Custom";
            cp.isCustom = true;
            cp.isEdited = false;
            s->draft = s->store.saveThemeToCatalog(cp);
            s->rebuildThemeList();
            s->syncFieldsFromDraft(hwnd);
          } else if (id == 344) { // Delete / Reset
            s->store.deleteOrResetTheme(s->draft.id);
            s->draft = s->store.savedTheme();
            s->br.rebuild(s->draft);
            if (s->onThemeChanged) s->onThemeChanged();
            s->rebuildThemeList();
            s->syncFieldsFromDraft(hwnd);
          } else if (id == IDOK || id == IDCANCEL) {
            s->store.setPreviewTheme(std::nullopt);
            if (s->onThemeChanged) s->onThemeChanged();
            DestroyWindow(hwnd);
          }
          return 0;
        }
        case WM_CLOSE:
          if (s) {
            s->store.setPreviewTheme(std::nullopt);
            if (s->onThemeChanged) s->onThemeChanged();
          }
          DestroyWindow(hwnd);
          return 0;
        case WM_NCDESTROY:
          if (s) {
            DeleteObject(s->fBody);
            DeleteObject(s->fBold);
            delete s;
          }
          return 0;
      }
      return DefWindowProcW(hwnd, msg, wp, lp);
    };
    wc.hInstance = hInst;
    wc.lpszClassName = L"ArkEThemeStudioModal";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    registered = true;
  }

  const std::string lang = store.language();
  DWORD exStyle = WS_EX_DLGMODALFRAME | (arke::isRtlLanguage(lang) ? WS_EX_LAYOUTRTL : 0);
  HWND hwnd = CreateWindowExW(exStyle, L"ArkEThemeStudioModal", toWide(arke::tr(lang, "app.themeStudio.title")).c_str(),
                              WS_POPUP | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 840, 580,
                              parent, nullptr, hInst, st);
  runModalLoop(hwnd, parent);
}

// =========================================================================
// 4. GIFT DIALOG (GDI+ High-Res Card Preview + PNG Export)
// =========================================================================
inline std::unique_ptr<Gdiplus::Bitmap> renderGiftBitmap(const arke::Memory& mem, const arke::VaultStore& store,
                                                         const std::wstring& recipient, const std::wstring& message,
                                                         const std::string& style) {
  auto bmp = std::make_unique<Gdiplus::Bitmap>(960, 1200, PixelFormat32bppARGB);
  Gdiplus::Graphics g(bmp.get());
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);

  auto t = store.activeTheme();
  Gdiplus::Color bg = toGpColor(t.bg), bg2 = toGpColor(t.bg2), fg = toGpColor(t.fg),
                 muted = toGpColor(t.fgMuted), accent = toGpColor(t.accent), line = toGpColor(t.line);
  if (style == "dark") {
    bg = Gdiplus::Color(255, 17, 16, 20); bg2 = Gdiplus::Color(255, 27, 25, 32);
    fg = Gdiplus::Color(255, 244, 242, 247); muted = Gdiplus::Color(255, 154, 149, 166);
    line = Gdiplus::Color(255, 47, 43, 56);
  } else if (style == "light") {
    bg = Gdiplus::Color(255, 245, 241, 234); bg2 = Gdiplus::Color(255, 234, 227, 216);
    fg = Gdiplus::Color(255, 24, 21, 18); muted = Gdiplus::Color(255, 109, 101, 91);
    line = Gdiplus::Color(255, 207, 197, 183);
  }

  g.Clear(bg);
  Gdiplus::SolidBrush cardBr(bg2);
  Gdiplus::Pen linePen(line, 2.0f);
  g.FillRectangle(&cardBr, 36, 36, 888, 1128);
  g.DrawRectangle(&linePen, 36, 36, 888, 1128);

  Gdiplus::FontFamily ff(L"Consolas");
  Gdiplus::Font fHdr(&ff, 18, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
  Gdiplus::Font fStory(&ff, 22, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  Gdiplus::Font fMeta(&ff, 16, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);

  Gdiplus::SolidBrush accBr(accent), fgBr(fg), mutBr(muted);
  std::wstring hdrTxt = toWide(arke::tr(store.language(), "gift.memoryGift"));
  g.DrawString(hdrTxt.c_str(), -1, &fHdr, Gdiplus::PointF(72, 68), &accBr);

  std::wstring photoW = store.resolveMediaPath(mem.photoPath).wstring();
  Gdiplus::Image photo(photoW.c_str());
  Gdiplus::SolidBrush phBg(bg);
  g.FillRectangle(&phBg, 72, 124, 816, 520);
  g.DrawRectangle(&linePen, 72, 124, 816, 520);
  if (photo.GetLastStatus() == Gdiplus::Ok && photo.GetWidth() > 0 && photo.GetHeight() > 0) {
    float sx = 816.0f / photo.GetWidth();
    float sy = 520.0f / photo.GetHeight();
    float sc = std::min(sx, sy);
    float dw = photo.GetWidth() * sc;
    float dh = photo.GetHeight() * sc;
    g.DrawImage(&photo, 72.0f + (816.0f - dw) * 0.5f, 124.0f + (520.0f - dh) * 0.5f, dw, dh);
  }

  std::wstring storyW = toWide(arke::storyToPlain(mem.story));
  Gdiplus::RectF sRc(72, 674, 816, 180);
  g.DrawString(storyW.c_str(), -1, &fStory, sRc, nullptr, &fgBr);

  if (!recipient.empty()) {
    std::wstring toLine = toWide(arke::tr(store.language(), "gift.to") + ": ") + recipient;
    g.DrawString(toLine.c_str(), -1, &fHdr, Gdiplus::PointF(72, 874), &accBr);
  }
  Gdiplus::RectF mRc(72, 916, 816, 130);
  g.DrawString(message.c_str(), -1, &fMeta, mRc, nullptr, &mutBr);

  std::wstring footW = toWide(arke::tr(store.language(), "gift.footer"));
  g.DrawString(footW.c_str(), -1, &fMeta, Gdiplus::PointF(72, 1096), &mutBr);
  return bmp;
}

inline void showGiftModal(HWND parent, HINSTANCE hInst, const arke::Memory& mem, const arke::VaultStore& store) {
  struct State {
    HINSTANCE hInst;
    arke::Memory mem;
    const arke::VaultStore& store;
    ThemeBrushes br;
    HFONT fBody = nullptr;
    HWND edRecip = nullptr, edMsg = nullptr, cbStyle = nullptr;
    std::unique_ptr<Gdiplus::Bitmap> preview;

    void refreshPreview(HWND hwnd) {
      wchar_t r[256]{}, m[1024]{};
      GetWindowTextW(edRecip, r, 256);
      GetWindowTextW(edMsg, m, 1024);
      int sel = static_cast<int>(SendMessageW(cbStyle, CB_GETCURSEL, 0, 0));
      const char* styles[3] = {"theme", "dark", "light"};
      std::string st = (sel >= 0 && sel < 3) ? styles[sel] : "theme";
      preview = renderGiftBitmap(mem, store, r, m, st);
      InvalidateRect(hwnd, nullptr, FALSE);
    }
  };
  auto* st = new State{hInst, mem, store};
  st->br.rebuild(store.activeTheme());
  st->fBody = createUiFont(10, false);

  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
      auto* s = reinterpret_cast<State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
      switch (msg) {
        case WM_CREATE: {
          auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
          s = reinterpret_cast<State*>(cs->lpCreateParams);
          SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(s));
          const std::string& lang = s->store.language();

          HWND l1 = CreateWindowExW(0, L"STATIC", toWide(arke::tr(lang, "gift.recipientLabel")).c_str(),
                                    WS_CHILD | WS_VISIBLE, 20, 20, 300, 20, hwnd, nullptr, s->hInst, nullptr);
          s->edRecip = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                       20, 44, 300, 26, hwnd, reinterpret_cast<HMENU>(401), s->hInst, nullptr);
          HWND l2 = CreateWindowExW(0, L"STATIC", toWide(arke::tr(lang, "gift.personalMessage")).c_str(),
                                    WS_CHILD | WS_VISIBLE, 20, 86, 300, 20, hwnd, nullptr, s->hInst, nullptr);
          s->edMsg = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", toWide(arke::tr(lang, "gift.message")).c_str(),
                                     WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL,
                                     20, 110, 300, 96, hwnd, reinterpret_cast<HMENU>(402), s->hInst, nullptr);
          HWND l3 = CreateWindowExW(0, L"STATIC", toWide(arke::tr(lang, "gift.backgroundStyle")).c_str(),
                                    WS_CHILD | WS_VISIBLE, 20, 222, 300, 20, hwnd, nullptr, s->hInst, nullptr);
          s->cbStyle = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
                                       20, 246, 300, 100, hwnd, reinterpret_cast<HMENU>(403), s->hInst, nullptr);
          SendMessageW(s->cbStyle, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"theme"));
          SendMessageW(s->cbStyle, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"dark"));
          SendMessageW(s->cbStyle, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"light"));
          SendMessageW(s->cbStyle, CB_SETCURSEL, 0, 0);

          HWND bSave = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "gift.download")).c_str(),
                                       WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 20, 410, 300, 34,
                                       hwnd, reinterpret_cast<HMENU>(404), s->hInst, nullptr);
          HWND bClose = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "app.themeStudio.close")).c_str(),
                                        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 20, 454, 300, 30,
                                        hwnd, reinterpret_cast<HMENU>(IDOK), s->hInst, nullptr);
          for (HWND h : {l1, s->edRecip, l2, s->edMsg, l3, s->cbStyle, bSave, bClose}) {
            SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          }
          s->refreshPreview(hwnd);
          return 0;
        }
        case WM_CTLCOLORSTATIC:
          if (s) {
            SetTextColor(reinterpret_cast<HDC>(wp), s->br.cFg);
            SetBkColor(reinterpret_cast<HDC>(wp), s->br.cBg);
            return reinterpret_cast<LRESULT>(s->br.bg);
          }
          break;
        case WM_PAINT:
          if (s) {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT cr; GetClientRect(hwnd, &cr);
            FillRect(hdc, &cr, s->br.bg);
            if (s->preview) {
              Gdiplus::Graphics g(hdc);
              g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
              g.DrawImage(s->preview.get(), 350, 20, 368, 460);
            }
            EndPaint(hwnd, &ps);
            return 0;
          }
          break;
        case WM_COMMAND:
          if (s) {
            int id = LOWORD(wp), code = HIWORD(wp);
            if ((id == 401 || id == 402) && code == EN_CHANGE) s->refreshPreview(hwnd);
            else if (id == 403 && code == CBN_SELCHANGE) s->refreshPreview(hwnd);
            else if (id == 404 && s->preview) {
              auto dst = saveFileDialog(hwnd, L"arke-gift.png", L"PNG Image (*.png)\0*.png\0", L"png");
              if (!dst.empty() && saveBitmapPng(*s->preview, dst)) {
                MessageBoxW(hwnd, toWide(arke::tr(s->store.language(), "app.toasts.giftGenerated")).c_str(), L"ARK-E", MB_OK);
              }
            } else if (id == IDOK || id == IDCANCEL) DestroyWindow(hwnd);
          }
          return 0;
        case WM_CLOSE: DestroyWindow(hwnd); return 0;
        case WM_NCDESTROY:
          if (s) { DeleteObject(s->fBody); delete s; }
          return 0;
      }
      return DefWindowProcW(hwnd, msg, wp, lp);
    };
    wc.hInstance = hInst;
    wc.lpszClassName = L"ArkEGiftModal";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    registered = true;
  }

  const std::string lang = store.language();
  DWORD exStyle = WS_EX_DLGMODALFRAME | (arke::isRtlLanguage(lang) ? WS_EX_LAYOUTRTL : 0);
  HWND hwnd = CreateWindowExW(exStyle, L"ArkEGiftModal", toWide(arke::tr(lang, "gift.titleFull")).c_str(),
                              WS_POPUP | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 754, 540,
                              parent, nullptr, hInst, st);
  runModalLoop(hwnd, parent);
}

// =========================================================================
// 5. ADD / EDIT MEMORY DIALOG
// =========================================================================
inline bool showAddEditMemoryModal(HWND parent, HINSTANCE hInst, arke::VaultStore& store, std::optional<arke::Memory> existing) {
  struct State {
    HINSTANCE hInst;
    arke::VaultStore& store;
    std::optional<arke::Memory> existing;
    ThemeBrushes br;
    HFONT fBody = nullptr;
    HWND edStory = nullptr, cbMood = nullptr, edLoc = nullptr;
    HWND edCmEmoji = nullptr, edCmName = nullptr;
    std::string cmColor = "#6bc577";
    arke::fs::path chosenPhoto;
    std::unique_ptr<Gdiplus::Image> thumb;
    bool saved = false;
    std::vector<arke::MoodDefinition> moods;

    void reloadMoods(const std::string& selVal) {
      SendMessageW(cbMood, CB_RESETCONTENT, 0, 0);
      moods = store.allMoods();
      int sel = 0;
      for (size_t i = 0; i < moods.size(); ++i) {
        SendMessageW(cbMood, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(toWide(moods[i].emoji + " " + moods[i].label).c_str()));
        if (moods[i].value == selVal) sel = static_cast<int>(i);
      }
      SendMessageW(cbMood, CB_SETCURSEL, sel, 0);
    }
  };
  auto* st = new State{hInst, store, std::move(existing)};
  st->br.rebuild(store.activeTheme());
  st->fBody = createUiFont(10, false);
  if (st->existing) {
    st->thumb = std::make_unique<Gdiplus::Image>(store.resolveMediaPath(st->existing->photoPath).wstring().c_str());
  }

  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
      auto* s = reinterpret_cast<State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
      switch (msg) {
        case WM_CREATE: {
          auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
          s = reinterpret_cast<State*>(cs->lpCreateParams);
          SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(s));
          const std::string& lang = s->store.language();

          HWND bPick = CreateWindowExW(0, L"BUTTON",
                                       toWide(arke::tr(lang, s->existing ? "chaos.changeImageGif" : "addMemory.clickToBrowse")).c_str(),
                                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 20, 168, 460, 30,
                                       hwnd, reinterpret_cast<HMENU>(501), s->hInst, nullptr);
          HWND lStory = CreateWindowExW(0, L"STATIC", toWide(arke::tr(lang, "addMemory.yourStory")).c_str(),
                                        WS_CHILD | WS_VISIBLE, 20, 210, 460, 20, hwnd, nullptr, s->hInst, nullptr);
          s->edStory = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT",
                                       s->existing ? toWide(arke::storyToPlain(s->existing->story)).c_str() : L"",
                                       WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | WS_VSCROLL,
                                       20, 232, 460, 96, hwnd, nullptr, s->hInst, nullptr);
          HWND lMood = CreateWindowExW(0, L"STATIC", toWide(arke::tr(lang, "addMemoryModal.mood")).c_str(),
                                       WS_CHILD | WS_VISIBLE, 20, 338, 120, 20, hwnd, nullptr, s->hInst, nullptr);
          s->cbMood = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                      20, 360, 460, 180, hwnd, nullptr, s->hInst, nullptr);

          // Inline custom mood creator row
          s->edCmEmoji = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"😌", WS_CHILD | WS_VISIBLE,
                                         20, 396, 46, 26, hwnd, nullptr, s->hInst, nullptr);
          s->edCmName = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                        72, 396, 208, 26, hwnd, nullptr, s->hInst, nullptr);
          HWND bCmCol = CreateWindowExW(0, L"BUTTON", L"Color", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                                        288, 396, 86, 26, hwnd, reinterpret_cast<HMENU>(502), s->hInst, nullptr);
          HWND bCmAdd = CreateWindowExW(0, L"BUTTON", toWide("+ " + arke::tr(lang, "chaos.add")).c_str(),
                                        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 382, 396, 98, 26,
                                        hwnd, reinterpret_cast<HMENU>(503), s->hInst, nullptr);

          HWND lLoc = CreateWindowExW(0, L"STATIC", toWide(arke::tr(lang, "addMemory.locationLabel")).c_str(),
                                      WS_CHILD | WS_VISIBLE, 20, 434, 460, 20, hwnd, nullptr, s->hInst, nullptr);
          s->edLoc = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT",
                                     (s->existing && s->existing->location) ? toWide(s->existing->location->name).c_str() : L"",
                                     WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 20, 456, 460, 26, hwnd, nullptr, s->hInst, nullptr);

          HWND bCancel = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "common.cancel")).c_str(),
                                         WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 260, 500, 100, 32,
                                         hwnd, reinterpret_cast<HMENU>(IDCANCEL), s->hInst, nullptr);
          HWND bSave = CreateWindowExW(0, L"BUTTON",
                                       toWide(arke::tr(lang, s->existing ? "chaos.saveChanges" : "addMemory.saveMemory")).c_str(),
                                       WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 370, 500, 110, 32,
                                       hwnd, reinterpret_cast<HMENU>(IDOK), s->hInst, nullptr);

          for (HWND h : {bPick, lStory, s->edStory, lMood, s->cbMood, s->edCmEmoji, s->edCmName, bCmCol, bCmAdd, lLoc, s->edLoc, bCancel, bSave}) {
            SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          }
          s->reloadMoods(s->existing ? s->existing->mood : "quiet-joy");
          return 0;
        }
        case WM_CTLCOLORSTATIC:
          if (s) {
            SetTextColor(reinterpret_cast<HDC>(wp), s->br.cFg);
            SetBkColor(reinterpret_cast<HDC>(wp), s->br.cBg);
            return reinterpret_cast<LRESULT>(s->br.bg);
          }
          break;
        case WM_PAINT:
          if (s) {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT cr; GetClientRect(hwnd, &cr);
            FillRect(hdc, &cr, s->br.bg);
            RECT ph{20, 16, 480, 158};
            paintCardBox(hdc, ph, s->br.cBg2, s->br.cLine);
            if (s->thumb && s->thumb->GetLastStatus() == Gdiplus::Ok && s->thumb->GetWidth() > 0) {
              Gdiplus::Graphics g(hdc);
              float sx = 440.0f / s->thumb->GetWidth();
              float sy = 130.0f / s->thumb->GetHeight();
              float sc = std::min(sx, sy);
              float dw = s->thumb->GetWidth() * sc;
              float dh = s->thumb->GetHeight() * sc;
              g.DrawImage(s->thumb.get(), 20.0f + (460.0f - dw) * 0.5f, 16.0f + (142.0f - dh) * 0.5f, dw, dh);
            }
            EndPaint(hwnd, &ps);
            return 0;
          }
          break;
        case WM_COMMAND:
          if (s) {
            int id = LOWORD(wp);
            if (id == 501) {
              auto p = openImageDialog(hwnd);
              if (!p.empty()) {
                s->chosenPhoto = arke::fs::path(p);
                s->thumb = std::make_unique<Gdiplus::Image>(p.c_str());
                InvalidateRect(hwnd, nullptr, TRUE);
              }
            } else if (id == 502) {
              pickColorDialog(hwnd, s->cmColor);
            } else if (id == 503) {
              wchar_t em[16]{}, nm[64]{};
              GetWindowTextW(s->edCmEmoji, em, 16);
              GetWindowTextW(s->edCmName, nm, 64);
              std::string nameUtf = toUtf8(nm);
              if (!nameUtf.empty()) {
                auto md = s->store.addCustomMood(nameUtf, toUtf8(em), s->cmColor);
                s->reloadMoods(md.value);
                SetWindowTextW(s->edCmName, L"");
              }
            } else if (id == IDOK) {
              wchar_t stBuf[4096]{}, locBuf[256]{};
              GetWindowTextW(s->edStory, stBuf, 4096);
              GetWindowTextW(s->edLoc, locBuf, 256);
              std::string story = toUtf8(stBuf);
              if (!s->existing && s->chosenPhoto.empty()) {
                MessageBoxW(hwnd, L"Please select a photo for this memory.", L"ARK-E", MB_ICONWARNING);
                return 0;
              }
              if (story.empty()) {
                MessageBoxW(hwnd, L"Please write a story.", L"ARK-E", MB_ICONWARNING);
                return 0;
              }
              int mIdx = static_cast<int>(SendMessageW(s->cbMood, CB_GETCURSEL, 0, 0));
              std::string moodVal = (mIdx >= 0 && mIdx < static_cast<int>(s->moods.size())) ? s->moods[mIdx].value : "quiet-joy";
              std::string loc = toUtf8(locBuf);
              if (s->existing) {
                s->store.updateMemory(s->existing->id, story, moodVal, loc, s->chosenPhoto);
              } else {
                s->store.addMemoryFromFile(s->chosenPhoto, story, moodVal, loc);
              }
              s->saved = true;
              DestroyWindow(hwnd);
            } else if (id == IDCANCEL) {
              DestroyWindow(hwnd);
            }
          }
          return 0;
        case WM_CLOSE: DestroyWindow(hwnd); return 0;
        case WM_NCDESTROY:
          if (s) { DeleteObject(s->fBody); }
          return 0;
      }
      return DefWindowProcW(hwnd, msg, wp, lp);
    };
    wc.hInstance = hInst;
    wc.lpszClassName = L"ArkEAddEditModal";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    registered = true;
  }

  const std::string lang = store.language();
  DWORD exStyle = WS_EX_DLGMODALFRAME | (arke::isRtlLanguage(lang) ? WS_EX_LAYOUTRTL : 0);
  HWND hwnd = CreateWindowExW(exStyle, L"ArkEAddEditModal",
                              toWide(arke::tr(lang, st->existing ? "chaos.editMemory" : "addMemory.title")).c_str(),
                              WS_POPUP | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 516, 586,
                              parent, nullptr, hInst, st);
  runModalLoop(hwnd, parent);
  bool ok = st->saved;
  delete st;
  return ok;
}

// =========================================================================
// 6. MEMORY DETAIL + DEPTH-3 THREADED REPLIES DIALOG
// =========================================================================
inline void showMemoryDetailModal(HWND parent, HINSTANCE hInst, arke::VaultStore& store,
                                  const std::string& memId, std::function<void()> onChanged) {
  store.incrementViewed(memId);
  if (onChanged) onChanged();

  struct ReplyRow {
    std::string replyId;
    int depth;
    std::string label;
    std::string linkUrl;
  };

  struct State {
    HINSTANCE hInst;
    arke::VaultStore& store;
    std::string memoryId;
    std::function<void()> onChanged;
    ThemeBrushes br;
    HFONT fBody = nullptr, fBold = nullptr;
    std::unique_ptr<Gdiplus::Image> photo;
    HWND listReplies = nullptr, edReply = nullptr, edLink = nullptr, lblReplyTarget = nullptr;
    std::optional<std::string> parentReplyId;
    std::vector<arke::fs::path> pendingImgs;
    std::vector<ReplyRow> flatReplies;

    void collectReplies(const arke::Memory& mem, const std::optional<std::string>& pid, int depth) {
      for (const auto& r : mem.replies) {
        if (r.parentReplyId != pid) continue;
        std::string prefix(static_cast<size_t>(depth * 3), ' ');
        if (depth > 0) prefix += "↳ ";
        std::string txt = arke::storyToPlain(r.content);
        if (!r.imagePaths.empty()) txt += " [+" + std::to_string(r.imagePaths.size()) + " img]";
        if (!r.links.empty()) txt += " [" + r.links[0].url + "]";
        flatReplies.push_back({r.id, depth, prefix + r.timestamp.substr(0, 10) + ": " + txt,
                               r.links.empty() ? "" : r.links[0].url});
        if (depth < 2) collectReplies(mem, r.id, depth + 1);
      }
    }

    void reload(HWND hwnd) {
      const arke::Memory* mem = store.findMemory(memoryId);
      if (!mem) { DestroyWindow(hwnd); return; }
      photo = std::make_unique<Gdiplus::Image>(store.resolveMediaPath(mem->photoPath).wstring().c_str());
      SendMessageW(listReplies, LB_RESETCONTENT, 0, 0);
      flatReplies.clear();
      collectReplies(*mem, std::nullopt, 0);
      for (const auto& row : flatReplies) {
        SendMessageW(listReplies, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(toWide(row.label).c_str()));
      }
      InvalidateRect(hwnd, nullptr, TRUE);
    }
  };

  auto* st = new State{hInst, store, memId, std::move(onChanged)};
  st->br.rebuild(store.activeTheme());
  st->fBody = createUiFont(9, false);
  st->fBold = createUiFont(10, true);

  static bool registered = false;
  if (!registered) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
      auto* s = reinterpret_cast<State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
      switch (msg) {
        case WM_CREATE: {
          auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
          s = reinterpret_cast<State*>(cs->lpCreateParams);
          SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(s));
          const std::string& lang = s->store.language();

          HWND bEdit = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "common.edit")).c_str(),
                                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 370, 12, 92, 28,
                                       hwnd, reinterpret_cast<HMENU>(601), s->hInst, nullptr);
          HWND bGift = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "common.gift")).c_str(),
                                       WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 470, 12, 92, 28,
                                       hwnd, reinterpret_cast<HMENU>(602), s->hInst, nullptr);
          HWND bForget = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "common.forget")).c_str(),
                                         WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 570, 12, 102, 28,
                                         hwnd, reinterpret_cast<HMENU>(603), s->hInst, nullptr);

          s->listReplies = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", nullptr,
                                           WS_CHILD | WS_VISIBLE | LBS_NOTIFY | WS_VSCROLL,
                                           20, 356, 652, 126, hwnd, reinterpret_cast<HMENU>(604), s->hInst, nullptr);

          HWND bReplyTo = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "memoryView.reply")).c_str(),
                                          WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 20, 488, 120, 26,
                                          hwnd, reinterpret_cast<HMENU>(605), s->hInst, nullptr);
          HWND bOpenLnk = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "common.link")).c_str(),
                                          WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 148, 488, 110, 26,
                                          hwnd, reinterpret_cast<HMENU>(606), s->hInst, nullptr);
          HWND bDelRep = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "memoryView.delete")).c_str(),
                                         WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 266, 488, 110, 26,
                                         hwnd, reinterpret_cast<HMENU>(607), s->hInst, nullptr);

          s->lblReplyTarget = CreateWindowExW(0, L"STATIC", toWide(arke::tr(lang, "memory.replyToSelf")).c_str(),
                                              WS_CHILD | WS_VISIBLE, 20, 524, 652, 20, hwnd, nullptr, s->hInst, nullptr);
          s->edReply = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                       WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL,
                                       20, 546, 652, 54, hwnd, nullptr, s->hInst, nullptr);
          s->edLink = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                      20, 608, 340, 26, hwnd, nullptr, s->hInst, nullptr);
          HWND bPhoto = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "memoryView.photoButton")).c_str(),
                                        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 368, 608, 100, 26,
                                        hwnd, reinterpret_cast<HMENU>(608), s->hInst, nullptr);
          HWND bResetTgt = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "common.cancel")).c_str(),
                                           WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 476, 608, 92, 26,
                                           hwnd, reinterpret_cast<HMENU>(609), s->hInst, nullptr);
          HWND bSend = CreateWindowExW(0, L"BUTTON", toWide(arke::tr(lang, "memoryView.send")).c_str(),
                                       WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON, 576, 608, 96, 26,
                                       hwnd, reinterpret_cast<HMENU>(610), s->hInst, nullptr);

          for (HWND h : {bEdit, bGift, bForget, s->listReplies, bReplyTo, bOpenLnk, bDelRep,
                         s->lblReplyTarget, s->edReply, s->edLink, bPhoto, bResetTgt, bSend}) {
            SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(s->fBody), TRUE);
          }
          s->reload(hwnd);
          return 0;
        }
        case WM_CTLCOLORSTATIC:
          if (s) {
            SetTextColor(reinterpret_cast<HDC>(wp), s->br.cAccent);
            SetBkColor(reinterpret_cast<HDC>(wp), s->br.cBg);
            return reinterpret_cast<LRESULT>(s->br.bg);
          }
          break;
        case WM_PAINT:
          if (s) {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT cr; GetClientRect(hwnd, &cr);
            FillRect(hdc, &cr, s->br.bg);

            const arke::Memory* mem = s->store.findMemory(s->memoryId);
            if (mem) {
              RECT ph{20, 48, 672, 240};
              paintCardBox(hdc, ph, s->br.cBg2, s->br.cLine);
              if (s->photo && s->photo->GetLastStatus() == Gdiplus::Ok && s->photo->GetWidth() > 0) {
                Gdiplus::Graphics g(hdc);
                float sx = 636.0f / s->photo->GetWidth();
                float sy = 180.0f / s->photo->GetHeight();
                float sc = std::min(sx, sy);
                float dw = s->photo->GetWidth() * sc;
                float dh = s->photo->GetHeight() * sc;
                g.DrawImage(s->photo.get(), 20.0f + (652.0f - dw) * 0.5f, 48.0f + (192.0f - dh) * 0.5f, dw, dh);
              }
              SetBkMode(hdc, TRANSPARENT);
              HFONT old = static_cast<HFONT>(SelectObject(hdc, s->fBody));
              SetTextColor(hdc, s->br.cMuted);
              std::string meta = mem->mood + " · " + mem->dateAdded.substr(0, 10);
              if (mem->location) meta += " · " + mem->location->name;
              meta += " · " + arke::trReplace(s->store.language(), "chaos.viewsWithCount", "count", std::to_string(mem->timesViewed));
              RECT mr{20, 248, 672, 268};
              DrawTextW(hdc, toWide(meta).c_str(), -1, &mr, DT_LEFT | DT_SINGLELINE);

              SelectObject(hdc, s->fBold);
              SetTextColor(hdc, s->br.cFg);
              RECT sr{20, 272, 672, 348};
              DrawTextW(hdc, toWide(arke::storyToPlain(mem->story)).c_str(), -1, &sr, DT_LEFT | DT_WORDBREAK);
              SelectObject(hdc, old);
            }
            EndPaint(hwnd, &ps);
            return 0;
          }
          break;
        case WM_COMMAND:
          if (s) {
            int id = LOWORD(wp);
            const arke::Memory* mem = s->store.findMemory(s->memoryId);
            if (id == 601 && mem) {
              if (showAddEditMemoryModal(hwnd, s->hInst, s->store, *mem)) {
                if (s->onChanged) s->onChanged();
                s->reload(hwnd);
              }
            } else if (id == 602 && mem) {
              showGiftModal(hwnd, s->hInst, *mem, s->store);
            } else if (id == 603) {
              const auto& lang = s->store.language();
              if (MessageBoxW(hwnd, toWide(arke::tr(lang, "memory.deleteConfirmMessage")).c_str(),
                              toWide(arke::tr(lang, "memory.deleteConfirm")).c_str(), MB_YESNO | MB_ICONWARNING) == IDYES) {
                s->store.deleteMemory(s->memoryId);
                if (s->onChanged) s->onChanged();
                DestroyWindow(hwnd);
              }
            } else if (id == 605) {
              int sel = static_cast<int>(SendMessageW(s->listReplies, LB_GETCURSEL, 0, 0));
              if (sel >= 0 && sel < static_cast<int>(s->flatReplies.size()) && s->flatReplies[sel].depth < 2) {
                s->parentReplyId = s->flatReplies[sel].replyId;
                std::string lbl = arke::trReplace(s->store.language(), "chaos.replyToPastSelf",
                                                  "layer", std::to_string(s->flatReplies[sel].depth + 2));
                SetWindowTextW(s->lblReplyTarget, toWide(lbl).c_str());
                SetFocus(s->edReply);
              }
            } else if (id == 606) {
              int sel = static_cast<int>(SendMessageW(s->listReplies, LB_GETCURSEL, 0, 0));
              if (sel >= 0 && sel < static_cast<int>(s->flatReplies.size()) && !s->flatReplies[sel].linkUrl.empty()) {
                ShellExecuteW(nullptr, L"open", toWide(s->flatReplies[sel].linkUrl).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
              }
            } else if (id == 607) {
              int sel = static_cast<int>(SendMessageW(s->listReplies, LB_GETCURSEL, 0, 0));
              if (sel >= 0 && sel < static_cast<int>(s->flatReplies.size())) {
                s->store.deleteReply(s->memoryId, s->flatReplies[sel].replyId);
                if (s->onChanged) s->onChanged();
                s->reload(hwnd);
              }
            } else if (id == 608) {
              auto p = openImageDialog(hwnd);
              if (!p.empty()) s->pendingImgs.emplace_back(p);
            } else if (id == 609) {
              s->parentReplyId.reset();
              SetWindowTextW(s->lblReplyTarget, toWide(arke::tr(s->store.language(), "memory.replyToSelf")).c_str());
            } else if (id == 610) {
              wchar_t rb[2048]{}, lb[512]{};
              GetWindowTextW(s->edReply, rb, 2048);
              GetWindowTextW(s->edLink, lb, 512);
              std::string rTxt = toUtf8(rb), lTxt = toUtf8(lb);
              if (!rTxt.empty() || !s->pendingImgs.empty() || !lTxt.empty()) {
                std::vector<std::string> links;
                if (!lTxt.empty()) links.push_back(lTxt);
                s->store.addReply(s->memoryId, rTxt, s->parentReplyId, s->pendingImgs, links);
                SetWindowTextW(s->edReply, L"");
                SetWindowTextW(s->edLink, L"");
                s->pendingImgs.clear();
                s->parentReplyId.reset();
                SetWindowTextW(s->lblReplyTarget, toWide(arke::tr(s->store.language(), "memory.replyToSelf")).c_str());
                if (s->onChanged) s->onChanged();
                s->reload(hwnd);
              }
            } else if (id == IDCANCEL) {
              DestroyWindow(hwnd);
            }
          }
          return 0;
        case WM_CLOSE: DestroyWindow(hwnd); return 0;
        case WM_NCDESTROY:
          if (s) { DeleteObject(s->fBody); DeleteObject(s->fBold); delete s; }
          return 0;
      }
      return DefWindowProcW(hwnd, msg, wp, lp);
    };
    wc.hInstance = hInst;
    wc.lpszClassName = L"ArkEMemoryDetailModal";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    registered = true;
  }

  const std::string lang = store.language();
  DWORD exStyle = WS_EX_DLGMODALFRAME | (arke::isRtlLanguage(lang) ? WS_EX_LAYOUTRTL : 0);
  HWND hwnd = CreateWindowExW(exStyle, L"ArkEMemoryDetailModal", toWide(arke::tr(lang, "common.memory_one")).c_str(),
                              WS_POPUP | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT, 708, 690,
                              parent, nullptr, hInst, st);
  runModalLoop(hwnd, parent);
}

} // namespace arke_win

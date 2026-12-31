#pragma once

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <objidl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <gdiplus.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "../core/i18n_data.hpp"
#include "../core/vault_store.hpp"

namespace arke_win {

inline std::wstring toWide(const std::string& utf8) {
  if (utf8.empty()) return {};
  int len = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
  if (len <= 0) return {};
  std::wstring out(static_cast<size_t>(len), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), len);
  return out;
}

inline std::string toUtf8(const std::wstring& wide) {
  if (wide.empty()) return {};
  int len = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
  if (len <= 0) return {};
  std::string out(static_cast<size_t>(len), '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(), len, nullptr, nullptr);
  return out;
}

inline COLORREF toColorRef(const std::string& hex) {
  uint8_t r = 0, g = 0, b = 0;
  arke::parseHexRgb(hex, r, g, b);
  return RGB(r, g, b);
}

inline Gdiplus::Color toGpColor(const std::string& hex, BYTE alpha = 255) {
  uint8_t r = 0, g = 0, b = 0;
  arke::parseHexRgb(hex, r, g, b);
  return Gdiplus::Color(alpha, r, g, b);
}

inline std::string colorRefToHex(COLORREF c) {
  char buf[16];
  snprintf(buf, sizeof(buf), "#%02x%02x%02x", GetRValue(c), GetGValue(c), GetBValue(c));
  return std::string(buf);
}

inline arke::fs::path getAppDataDir() {
  PWSTR path = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &path)) && path) {
    arke::fs::path p = arke::fs::path(path) / "ArkE";
    CoTaskMemFree(path);
    return p;
  }
  return arke::fs::current_path() / "ArkE_Data";
}

inline void syncWindowsAutostart(const arke::StartupSettings& s) {
  HKEY hKey = nullptr;
  if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                    0, KEY_SET_VALUE | KEY_QUERY_VALUE, &hKey) != ERROR_SUCCESS) {
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, nullptr, 0, KEY_SET_VALUE, nullptr, nullptr, nullptr) != ERROR_SUCCESS) {
      return;
    }
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                      0, KEY_SET_VALUE | KEY_QUERY_VALUE, &hKey) != ERROR_SUCCESS) {
      return;
    }
  }
  if (!s.runAtStartup && !s.runAtStartupInTray) {
    RegDeleteValueW(hKey, L"ArkE");
    RegCloseKey(hKey);
    return;
  }
  wchar_t exePath[MAX_PATH]{};
  GetModuleFileNameW(nullptr, exePath, MAX_PATH);
  std::wstring cmd = L"\"";
  cmd += exePath;
  cmd += L"\"";
  if (s.runAtStartupInTray) cmd += L" --tray";
  RegSetValueExW(hKey, L"ArkE", 0, REG_SZ,
                 reinterpret_cast<const BYTE*>(cmd.c_str()),
                 static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
  RegCloseKey(hKey);
}

inline std::unique_ptr<Gdiplus::Bitmap> loadPngResource(HINSTANCE hInst, int resId) {
  HRSRC hRes = FindResourceW(hInst, MAKEINTRESOURCEW(resId), RT_RCDATA);
  if (!hRes) return nullptr;
  DWORD sz = SizeofResource(hInst, hRes);
  HGLOBAL hMem = LoadResource(hInst, hRes);
  if (!hMem || sz == 0) return nullptr;
  void* ptr = LockResource(hMem);
  if (!ptr) return nullptr;

  HGLOBAL hBuf = GlobalAlloc(GMEM_MOVEABLE, sz);
  if (!hBuf) return nullptr;
  void* dst = GlobalLock(hBuf);
  memcpy(dst, ptr, sz);
  GlobalUnlock(hBuf);

  IStream* stream = nullptr;
  if (FAILED(CreateStreamOnHGlobal(hBuf, TRUE, &stream))) {
    GlobalFree(hBuf);
    return nullptr;
  }
  auto bmp = std::make_unique<Gdiplus::Bitmap>(stream);
  stream->Release();
  if (bmp->GetLastStatus() != Gdiplus::Ok) return nullptr;
  return bmp;
}

inline bool getEncoderClsid(const WCHAR* format, CLSID* pClsid) {
  UINT num = 0, size = 0;
  Gdiplus::GetImageEncodersSize(&num, &size);
  if (size == 0) return false;
  std::vector<uint8_t> buf(size);
  auto* pInfo = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
  Gdiplus::GetImageEncoders(num, size, pInfo);
  for (UINT j = 0; j < num; ++j) {
    if (wcscmp(pInfo[j].MimeType, format) == 0) {
      *pClsid = pInfo[j].Clsid;
      return true;
    }
  }
  return false;
}

inline bool saveBitmapPng(Gdiplus::Bitmap& bmp, const std::wstring& path) {
  CLSID pngClsid{};
  if (!getEncoderClsid(L"image/png", &pngClsid)) return false;
  return bmp.Save(path.c_str(), &pngClsid, nullptr) == Gdiplus::Ok;
}

inline std::wstring openImageDialog(HWND owner) {
  wchar_t file[MAX_PATH]{};
  OPENFILENAMEW ofn{};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = owner;
  ofn.lpstrFilter = L"Images (*.png;*.jpg;*.jpeg;*.webp;*.gif;*.bmp)\0*.png;*.jpg;*.jpeg;*.webp;*.gif;*.bmp\0All Files (*.*)\0*.*\0";
  ofn.lpstrFile = file;
  ofn.nMaxFile = MAX_PATH;
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
  if (GetOpenFileNameW(&ofn)) return std::wstring(file);
  return {};
}

inline std::wstring openZipDialog(HWND owner) {
  wchar_t file[MAX_PATH]{};
  OPENFILENAMEW ofn{};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = owner;
  ofn.lpstrFilter = L"ARK-E Archive (*.arke;*.zip)\0*.arke;*.zip\0All Files (*.*)\0*.*\0";
  ofn.lpstrFile = file;
  ofn.nMaxFile = MAX_PATH;
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
  if (GetOpenFileNameW(&ofn)) return std::wstring(file);
  return {};
}

inline std::wstring saveFileDialog(HWND owner, const wchar_t* defName, const wchar_t* filter, const wchar_t* defExt) {
  wchar_t file[MAX_PATH]{};
  wcsncpy(file, defName, MAX_PATH - 1);
  OPENFILENAMEW ofn{};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = owner;
  ofn.lpstrFilter = filter;
  ofn.lpstrFile = file;
  ofn.nMaxFile = MAX_PATH;
  ofn.lpstrDefExt = defExt;
  ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
  if (GetSaveFileNameW(&ofn)) return std::wstring(file);
  return {};
}

inline bool pickColorDialog(HWND owner, std::string& hexInOut) {
  static COLORREF custom[16]{};
  CHOOSECOLORW cc{};
  cc.lStructSize = sizeof(cc);
  cc.hwndOwner = owner;
  cc.lpCustColors = custom;
  cc.rgbResult = toColorRef(hexInOut);
  cc.Flags = CC_FULLOPEN | CC_RGBINIT;
  if (ChooseColorW(&cc)) {
    hexInOut = colorRefToHex(cc.rgbResult);
    return true;
  }
  return false;
}

inline HFONT createUiFont(int pt, bool bold = false) {
  return CreateFontW(-MulDiv(pt, 96, 72), 0, 0, 0, bold ? FW_BOLD : FW_NORMAL,
                     FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                     CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_MODERN,
                     L"Consolas");
}

struct ThemeBrushes {
  HBRUSH bg = nullptr;
  HBRUSH bg2 = nullptr;
  HBRUSH accent = nullptr;
  COLORREF cBg = 0, cBg2 = 0, cFg = 0, cMuted = 0, cAccent = 0, cOnAccent = 0, cLine = 0;

  void rebuild(const arke::ThemeConfig& t) {
    destroy();
    cBg = toColorRef(t.bg);
    cBg2 = toColorRef(t.bg2);
    cFg = toColorRef(t.fg);
    cMuted = toColorRef(t.fgMuted);
    cAccent = toColorRef(t.accent);
    cOnAccent = toColorRef(arke::contrastOnAccent(t.accent));
    cLine = toColorRef(t.line);
    bg = CreateSolidBrush(cBg);
    bg2 = CreateSolidBrush(cBg2);
    accent = CreateSolidBrush(cAccent);
  }

  void destroy() {
    if (bg) { DeleteObject(bg); bg = nullptr; }
    if (bg2) { DeleteObject(bg2); bg2 = nullptr; }
    if (accent) { DeleteObject(accent); accent = nullptr; }
  }

  ~ThemeBrushes() { destroy(); }
};

inline void runModalLoop(HWND modalHwnd, HWND parentHwnd) {
  if (parentHwnd) EnableWindow(parentHwnd, FALSE);
  ShowWindow(modalHwnd, SW_SHOW);
  UpdateWindow(modalHwnd);

  MSG msg;
  while (IsWindow(modalHwnd) && GetMessageW(&msg, nullptr, 0, 0)) {
    if (!IsDialogMessageW(modalHwnd, &msg)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  if (parentHwnd) {
    EnableWindow(parentHwnd, TRUE);
    SetForegroundWindow(parentHwnd);
  }
}

} // namespace arke_win
